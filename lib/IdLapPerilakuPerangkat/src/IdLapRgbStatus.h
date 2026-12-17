#pragma once

#include <stdint.h>

// Whole-pixel priority: detection replaces USB status, never adds to it.
class IdLapRgbStatus {
 public:
  void detect(uint32_t nowMs) {
    detecting_ = true;
    detectedAtMs_ = nowMs;
  }

  uint32_t color(uint32_t nowMs, bool usbPlugged) {
    if (detecting_ && static_cast<uint32_t>(nowMs - detectedAtMs_) >= 150)
      detecting_ = false;
    if (detecting_) return 0x00ff00;
    return usbPlugged ? 0x030303 : 0xff0000;
  }

 private:
  bool detecting_ = false;
  uint32_t detectedAtMs_ = 0;
};
