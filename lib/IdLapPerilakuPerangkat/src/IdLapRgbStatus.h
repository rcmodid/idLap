#pragma once

#include <stdint.h>

// Whole-pixel priority: detection replaces USB status, never adds to it.
class IdLapRgbStatus {
 public:
  static constexpr uint32_t kDetectionMs = 200;
  static constexpr uint32_t kBlinkHalfMs = 500;

  void detect(uint32_t nowMs) {
    detecting_ = true;
    detectedAtMs_ = nowMs;
  }

  uint32_t color(uint32_t nowMs, bool appConnected) {
    if (detecting_ && static_cast<uint32_t>(nowMs - detectedAtMs_) >= kDetectionMs)
      detecting_ = false;
    if (detecting_) return 0x00ff00;
    if (appConnected) return 0x030303;  // Dim white: timing app connected.
    // Red blink, 500 ms on / 500 ms off, until the timing app connects.
    return nowMs % (2 * kBlinkHalfMs) < kBlinkHalfMs ? 0xff0000 : 0x000000;
  }

 private:
  bool detecting_ = false;
  uint32_t detectedAtMs_ = 0;
};
