#include "IdLapRgbLed.h"

#if defined(ARDUINO) && IDLAP_AKTIF_WS2812
#include <Arduino.h>
#include <driver/rmt.h>
#include <IdLapPinout.h>
#include "IdLapRgbTransferState.h"

namespace {
rmt_obj_t* pixel = nullptr;
rmt_data_t items[24] = {};
IdLapRgbTransferState transfer;

bool sendColor(uint32_t rgb) {
  // WS2812 wire order is GRB. At 100 ns per tick, match the Arduino
  // NeoPixel waveform while the hardware sends all 24 bits asynchronously.
  const uint8_t channels[] = {static_cast<uint8_t>(rgb >> 8),
                              static_cast<uint8_t>(rgb >> 16),
                              static_cast<uint8_t>(rgb)};
  uint8_t index = 0;
  for (uint8_t channel : channels) {
    for (uint8_t mask = 0x80; mask != 0; mask >>= 1) {
      const bool high = (channel & mask) != 0;
      items[index].level0 = 1;
      items[index].duration0 = high ? 8 : 4;
      items[index].level1 = 0;
      items[index].duration1 = high ? 4 : 8;
      ++index;
    }
  }
  return rmtWrite(pixel, items, 24);
}
}

bool idLapRgbBegin() {
  if (pixel != nullptr) return true;
  // IR was allocated first with rmtInit(). The same allocator now uses TX1.
  pixel = rmtInit(idlap_pins::decoderRgbData, RMT_TX_MODE, RMT_MEM_64);
  if (pixel == nullptr) return false;
  rmtSetTick(pixel, 100);
  if (!sendColor(0)) return false;
  transfer.wrote(0, micros());
  return true;
}

void idLapRgbWrite(unsigned long rgb) {
  if (pixel == nullptr || !transfer.canWrite(rgb, micros(),
      rmt_wait_tx_done(RMT_CHANNEL_1, 0) == ESP_OK)) return;
  if (sendColor(rgb)) transfer.wrote(rgb, micros());
}
#endif
