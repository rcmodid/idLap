#include "IdLapDecoderBluetooth.h"

#if defined(ARDUINO) && defined(IDLAP_PROFIL_DECODER) && IDLAP_AKTIF_BLE
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLE2902.h>
#include <esp_bt_main.h>
#include <IdLapDecoderProtocol.h>
#include <IdLapTransportSession.h>
#include <atomic>
#include <freertos/queue.h>
#include <freertos/task.h>

namespace {
constexpr char kService[] = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
constexpr char kRx[] = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
constexpr char kTx[] = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";
constexpr size_t kFrameCapacity = 32;
constexpr size_t kIndicationCapacity = 244;
constexpr int kConfirmationPending = -1;
constexpr uint32_t kConfirmationTimeoutMs = 5000;
struct Frame { uint32_t session; char text[kFrameCapacity]; };
struct Input { uint32_t connection; uint8_t size; char bytes[64]; };
QueueHandle_t txQueue = nullptr;
QueueHandle_t rxQueue = nullptr;
std::atomic<uint32_t> connection{0}; // Connection ID + 1; zero means disconnected.
std::atomic<bool> subscribed{false};
std::atomic<bool> congested{false};
std::atomic<uint16_t> payloadSize{20};
std::atomic<int> confirmation{kConfirmationPending};
std::atomic<bool> advertisingOn{false};
std::atomic<int> gattsInterface{0};
std::atomic<uint32_t> overflowSession{0};
uint16_t rxHandle = 0;
uint16_t txHandle = 0;
uint16_t cccdHandle = 0;
esp_bd_addr_t remoteAddress{};

void gapEvent(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t* param) {
  if (event == ESP_GAP_BLE_ADV_START_COMPLETE_EVT)
    advertisingOn.store(param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS);
  else if (event == ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT &&
           param->adv_stop_cmpl.status == ESP_BT_STATUS_SUCCESS)
    advertisingOn.store(false);
}

// Stack callbacks copy only a bounded amount of data. All session handling,
// advertising and outgoing BLE operations take place in the worker.
void gattsEvent(esp_gatts_cb_event_t event, esp_gatt_if_t interface,
                esp_ble_gatts_cb_param_t* param) {
  if (event == ESP_GATTS_CONNECT_EVT) {
    advertisingOn.store(false);
    subscribed.store(false);
    congested.store(false);
    payloadSize.store(20);
    confirmation.store(kConfirmationPending);
    gattsInterface.store(interface);
    memcpy(remoteAddress, param->connect.remote_bda, sizeof(remoteAddress));
    connection.store(static_cast<uint32_t>(param->connect.conn_id) + 1);
  } else if (event == ESP_GATTS_DISCONNECT_EVT) {
    connection.store(0);
    subscribed.store(false);
  } else if (event == ESP_GATTS_CONGEST_EVT) {
    congested.store(param->congest.congested);
  } else if (event == ESP_GATTS_MTU_EVT) {
    payloadSize.store(min(static_cast<size_t>(param->mtu.mtu - 3), kIndicationCapacity));
  } else if (event == ESP_GATTS_CONF_EVT &&
             connection.load() == static_cast<uint32_t>(param->conf.conn_id) + 1) {
    confirmation.store(param->conf.status);
  } else if (event == ESP_GATTS_WRITE_EVT && !param->write.is_prep) {
    const auto& write = param->write;
    if (write.handle == cccdHandle && write.len == 2) {
      subscribed.store((write.value[0] & 2) != 0);
    } else if (write.handle == rxHandle && write.len > 0 && write.len <= sizeof(Input::bytes)) {
      Input input{};
      input.connection = static_cast<uint32_t>(write.conn_id) + 1;
      input.size = write.len;
      memcpy(input.bytes, write.value, input.size);
      xQueueSend(rxQueue, &input, 0);
    }
  }
}

void worker(void*) {
  char name[24];
  snprintf(name, sizeof(name), "idLap-Decoder-%04X", static_cast<unsigned>((ESP.getEfuseMac() >> 32) & 0xffff));
  BLEDevice::init(name);
  if (esp_bluedroid_get_status() != ESP_BLUEDROID_STATUS_ENABLED) {
    vTaskDelete(nullptr);
    return;
  }
  BLEDevice::setCustomGattsHandler(gattsEvent);
  BLEDevice::setCustomGapHandler(gapEvent);
  BLEDevice::setMTU(kIndicationCapacity + 3);
  BLEServer* server = BLEDevice::createServer();
  BLEService* service = server->createService(kService);
  BLECharacteristic* rx = service->createCharacteristic(kRx,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  BLECharacteristic* tx = service->createCharacteristic(kTx, BLECharacteristic::PROPERTY_INDICATE);
  BLE2902* cccd = new BLE2902();
  tx->addDescriptor(cccd);
  service->start();
  rxHandle = rx->getHandle();
  txHandle = tx->getHandle();
  cccdHandle = cccd->getHandle();
  BLEAdvertising* advertising = server->getAdvertising();
  BLEAdvertisementData advertisement;
  advertisement.setFlags(0x06);
  advertisement.setCompleteServices(BLEUUID(kService));
  advertising->setAdvertisementData(advertisement);
  BLEAdvertisementData scanResponse;
  scanResponse.setName(name);
  advertising->setScanResponseData(scanResponse);
  advertising->setScanResponse(true);
  // Keep discovery available while giving ESP-NOW more airtime at idle.
  advertising->setMinInterval(1600); // 1000 ms.
  advertising->setMaxInterval(2400); // 1500 ms.
  uint32_t advertisingAttemptAt = millis() - 250;
  uint32_t closeAttemptAt = millis() - 250;
  uint32_t session = 0, previousLink = 0, connectedAt = 0;
  bool closing = false;
  uint8_t pending[kIndicationCapacity];
  size_t pendingSize = 0;
  bool awaitingConfirmation = false;
  uint32_t sentAt = 0;
  IdLapDecoderProtocol parser;
  for (;;) {
    const uint32_t link = connection.load();
    if (link != previousLink) {
      idLapTransportSession.release(session);
      session = 0;
      previousLink = link;
      connectedAt = millis();
      closing = false;
      pendingSize = 0;
      awaitingConfirmation = false;
      parser = IdLapDecoderProtocol{};
      closeAttemptAt = millis() - 250;
      if (link == 0) {
        xQueueReset(rxQueue);
        xQueueReset(txQueue);
      } else {
        // Request a shorter connection interval so confirmed lap batches do
        // not wait behind a long BLE connection interval. ESP-NOW remains
        // in its own receive task. The phone may negotiate a different interval.
        esp_ble_conn_update_params_t params{};
        memcpy(params.bda, remoteAddress, sizeof(params.bda));
        params.min_int = 24; // 30 ms.
        params.max_int = 36; // 45 ms.
        params.latency = 0;
        params.timeout = 400; // 4 s supervision timeout.
        esp_ble_gap_update_conn_params(&params);
      }
    }
    if (link == 0) {
      const bool available = idLapTransportSession.current() == 0;
      if (available != advertisingOn.load() && millis() - advertisingAttemptAt >= 250) {
        advertisingAttemptAt = millis();
        if (available) advertising->start();
        else advertising->stop();
      }
    } else if (!closing) {
      const uint32_t active = idLapTransportSession.current();
      if ((active != 0 && active != session) ||
          (session != 0 && (!subscribed.load() || overflowSession.load() == session)) ||
          (session == 0 && millis() - connectedAt >= 10000)) {
        closing = true;
      }
      Input input;
      for (uint8_t budget = 0; !closing && budget < 4 && xQueueReceive(rxQueue, &input, 0) == pdTRUE; ++budget) {
        if (input.connection != link || !subscribed.load()) continue;
        for (size_t i = 0; i < input.size; ++i) {
          char reply[kFrameCapacity];
          if (!parser.feed(input.bytes[i], millis(), reply, sizeof(reply))) continue;
          if (!idLapTransportSession.owns(session)) {
            if (parser.lastCommand() == 'F') continue;
            session = idLapTransportSession.claim(IdLapTransport::Bluetooth);
            if (session == 0) { closing = true; break; }
          }
          Frame frame{};
          frame.session = session;
          memcpy(frame.text, reply, strlen(reply) + 1);
          if (xQueueSend(txQueue, &frame, 0) != pdTRUE) { closing = true; break; }
        }
      }
      if (awaitingConfirmation) {
        const int status = confirmation.load();
        if (status == ESP_GATT_OK) {
          awaitingConfirmation = false;
          pendingSize = 0;
        } else if (status != kConfirmationPending || millis() - sentAt >= kConfirmationTimeoutMs) {
          // A broken ATT transaction must be reported as a lost connection.
          closing = true;
        }
      }
      if (!closing && !awaitingConfirmation && subscribed.load() && !congested.load()) {
        // Keep a submitted batch until ATT confirmation. Pack multiple complete
        // ZRound frames into a negotiated MTU, preserving their original order.
        Frame frame;
        const size_t capacity = payloadSize.load();
        for (uint8_t budget = 0; budget < 16 && xQueuePeek(txQueue, &frame, 0) == pdTRUE; ++budget) {
          if (frame.session != session || !idLapTransportSession.owns(session)) {
            xQueueReceive(txQueue, &frame, 0);
            continue;
          }
          const size_t length = strlen(frame.text);
          if (pendingSize + length > capacity) break;
          xQueueReceive(txQueue, &frame, 0);
          memcpy(pending + pendingSize, frame.text, length);
          pendingSize += length;
        }
        if (pendingSize != 0) {
          confirmation.store(kConfirmationPending);
          if (esp_ble_gatts_send_indicate(static_cast<esp_gatt_if_t>(gattsInterface.load()),
                link - 1, txHandle, pendingSize, pending, true) == ESP_OK) {
            awaitingConfirmation = true;
            sentAt = millis();
          }
          // A rejected submission stays in pending and is retried by the worker.
        }
      }
    }
    if (link != 0 && closing && millis() - closeAttemptAt >= 250) {
      closeAttemptAt = millis();
      server->disconnect(link - 1);
    }
    // Release only after the controller reports that the connection is gone.
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
} // namespace

void idLapBluetoothBegin() {
  txQueue = xQueueCreate(128, sizeof(Frame));
  rxQueue = xQueueCreate(8, sizeof(Input));
  if (txQueue != nullptr && rxQueue != nullptr)
    xTaskCreate(worker, "idlap-ble", 6144, nullptr, tskIDLE_PRIORITY, nullptr);
}

void idLapBluetoothPublish(const char* text, uint32_t session) {
  if (txQueue == nullptr || text == nullptr) return;
  Frame frame{};
  frame.session = session;
  const size_t length = strnlen(text, sizeof(frame.text));
  if (length == 0 || length >= sizeof(frame.text)) return;
  memcpy(frame.text, text, length);
  if (xQueueSend(txQueue, &frame, 0) != pdTRUE) overflowSession.store(session);
}
#endif
