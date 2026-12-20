#include "IdLapDecoderBle.h"

#if defined(IDLAP_AKTIF_BLE) && IDLAP_AKTIF_BLE
#include <NimBLEDevice.h>
#include <esp_system.h>
#include <algorithm>
#include "nimble/porting/nimble/include/nimble/nimble_port.h"

namespace {
constexpr char kService[] = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char kRx[] = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char kTx[] = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

struct Frame {
  uint8_t size;
  uint8_t data[32];
};

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
char rx[256];
size_t rxHead, rxCount;
constexpr size_t kTxCapacity = 32;
Frame tx[kTxCapacity];
size_t txHead, txCount;
bool subscribed;
uint32_t session, drops;

// Only NimBLE's host task touches the connection and the partially sent frame.
NimBLECharacteristic* output;
ble_npl_callout txTimer;
uint16_t connId, mtu = 23;
size_t offset;

void resetStream() {
  offset = 0;
  portENTER_CRITICAL(&mux);
  subscribed = false;
  txCount = rxCount = 0;
  ++session;
  portEXIT_CRITICAL(&mux);
}

void scheduleTx() {
  ble_npl_callout_reset(&txTimer, ble_npl_time_ms_to_ticks32(10));
}

void sendPending(ble_npl_event*) {
  if (!idLapBleReady()) return;
  for (unsigned budget = 0; budget < 4; ++budget) {
    portENTER_CRITICAL(&mux);
    Frame* frame = txCount ? &tx[txHead] : nullptr;
    portEXIT_CRITICAL(&mux);
    if (!frame) break;
    // The producer cannot reuse this slot until the last chunk is accepted.
    const size_t chunk = std::min<size_t>(mtu - 3, frame->size - offset);
    auto* packet = ble_hs_mbuf_from_flat(frame->data + offset, chunk);
    if (!packet || ble_gatts_notify_custom(connId, output->getHandle(), packet) != 0) {
      break;  // Retry this chunk after congestion clears.
    }
    offset += chunk;
    if (offset == frame->size) {
      offset = 0;
      portENTER_CRITICAL(&mux);
      txHead = (txHead + 1) % kTxCapacity;
      --txCount;
      portEXIT_CRITICAL(&mux);
    }
  }
  scheduleTx();
}

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, ble_gap_conn_desc* desc) override {
    connId = desc->conn_handle;
    mtu = 23;
  }

  void onMTUChange(uint16_t value, ble_gap_conn_desc*) override { mtu = value; }

  void onDisconnect(NimBLEServer*, ble_gap_conn_desc*) override {
    resetStream();  // NimBLE restarts advertising after this callback.
  }
} serverCallbacks;

class CharacteristicCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* input) override {
    const auto value = input->getValue();
    portENTER_CRITICAL(&mux);
    const size_t copied = std::min<size_t>(value.length(), sizeof(rx) - rxCount);
    for (size_t i = 0; i < copied; ++i) {
      rx[(rxHead + rxCount + i) % sizeof(rx)] = value.data()[i];
    }
    rxCount += copied;
    drops += value.length() - copied;
    portEXIT_CRITICAL(&mux);
  }

  void onSubscribe(NimBLECharacteristic*, ble_gap_conn_desc*, uint16_t flags) override {
    if (!(flags & 1)) {
      resetStream();
      return;
    }
    portENTER_CRITICAL(&mux);
    subscribed = true;
    portEXIT_CRITICAL(&mux);
    scheduleTx();
  }
} characteristicCallbacks;

void enqueue(const char* data, const uint32_t* replySession) {
  const size_t length = strnlen(data, sizeof(Frame::data) + 1);
  portENTER_CRITICAL(&mux);
  if (subscribed && (!replySession || *replySession == session)) {
    if (txCount == kTxCapacity || length > sizeof(Frame::data)) {
      ++drops;
    } else if (length) {
      Frame& frame = tx[(txHead + txCount++) % kTxCapacity];
      frame.size = length;
      memcpy(frame.data, data, length);
    }
  }
  portEXIT_CRITICAL(&mux);
}
}  // namespace

void idLapBleBegin() {
  uint8_t mac[6];
  if (esp_read_mac(mac, ESP_MAC_WIFI_STA) != ESP_OK) return;
  char name[24];
  snprintf(name, sizeof(name), "idLap-Decoder-%02X%02X", mac[4], mac[5]);
  NimBLEDevice::init(name);
  NimBLEDevice::setMTU(247);
  auto* server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCallbacks, false);
  server->advertiseOnDisconnect(true);
  auto* service = server->createService(kService);
  auto* input = service->createCharacteristic(kRx, NIMBLE_PROPERTY::WRITE |
                                                   NIMBLE_PROPERTY::WRITE_NR);
  input->setCallbacks(&characteristicCallbacks);
  output = service->createCharacteristic(kTx, NIMBLE_PROPERTY::NOTIFY);
  output->setCallbacks(&characteristicCallbacks);
  service->start();
  ble_npl_callout_init(&txTimer, nimble_port_get_dflt_eventq(), sendPending, nullptr);

  NimBLEAdvertisementData adv, scan;
  adv.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  adv.setCompleteServices(NimBLEUUID(kService));
  scan.setName(name);
  auto* advertising = NimBLEDevice::getAdvertising();
  advertising->setMinInterval(160);  // 100–150 ms between advertisements.
  advertising->setMaxInterval(240);
  advertising->setAdvertisementData(adv);
  advertising->setScanResponseData(scan);
  advertising->start();
}

bool idLapBleReady() {
  portENTER_CRITICAL(&mux);
  const bool ready = subscribed;
  portEXIT_CRITICAL(&mux);
  return ready;
}

size_t idLapBleRead(char* data, size_t capacity, uint32_t& stream) {
  portENTER_CRITICAL(&mux);
  stream = session;
  const size_t size = std::min(rxCount, capacity);
  for (size_t i = 0; i < size; ++i) {
    data[i] = rx[rxHead];
    rxHead = (rxHead + 1) % sizeof(rx);
  }
  rxCount -= size;
  portEXIT_CRITICAL(&mux);
  return size;
}

void idLapBlePublish(const char* data) { enqueue(data, nullptr); }
void idLapBleReply(const char* data, uint32_t stream) { enqueue(data, &stream); }

uint32_t idLapBleDrops() {
  portENTER_CRITICAL(&mux);
  const uint32_t value = drops;
  portEXIT_CRITICAL(&mux);
  return value;
}
#endif
