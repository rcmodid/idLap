#include "IdLapRgbLed.h"

#if defined(ARDUINO) && IDLAP_AKTIF_WS2812
#include <Arduino.h>
#include <driver/rmt.h>
#include <IdLapPinout.h>
#include "IdLapRgbTransferState.h"

namespace {
bool ready = false;
IdLapRgbTransferState transfer;
}

bool idLapRgbBegin() {
  if (ready) return true;
  // IR was allocated first with rmtInit(). The core allocator now uses TX1.
  neopixelWrite(idlap_pins::decoderRgbData, 0, 0, 0);
  ready = rmt_wait_tx_done(RMT_CHANNEL_1, 0) == ESP_OK;
  transfer.wrote(0, micros());
  return ready;
}

void idLapRgbWrite(unsigned long rgb) {
  if (!ready || !transfer.canWrite(rgb, micros(),
      rmt_wait_tx_done(RMT_CHANNEL_1, 0) == ESP_OK)) return;
  neopixelWrite(idlap_pins::decoderRgbData, (rgb >> 16) & 255,
                (rgb >> 8) & 255, rgb & 255);
  transfer.wrote(rgb, micros());
}
#endif
