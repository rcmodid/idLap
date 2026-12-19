#pragma once

#include <stdint.h>

// RF noise-floor peak over a five-second window. The caller serializes
// record() and take() between the driver's callback and the main loop.
class RadioNoise {
 public:
  static constexpr uint32_t kIntervalMs = 5000;
  static constexpr uint8_t kUnavailable = 255;

  void record(int noiseDbm) {
    // Reject absent/out-of-range radio metadata.
    if (noiseDbm < -120 || noiseDbm >= 0) return;
    if (noiseDbm > peakDbm_) peakDbm_ = noiseDbm;
  }

  bool due(uint32_t nowMs) const {
    return static_cast<uint32_t>(nowMs - sentAtMs_) >= kIntervalMs;
  }

  bool take(uint32_t nowMs, uint8_t* level) {
    if (!due(nowMs)) return false;
    sentAtMs_ = nowMs;
    if (peakDbm_ == -128) {
      *level = kUnavailable;
    } else if (peakDbm_ <= -95) {
      *level = 0;
    } else if (peakDbm_ >= -65) {
      *level = 100;
    } else {
      *level = static_cast<uint8_t>((peakDbm_ + 95) * 100 / 30);
    }
    peakDbm_ = -128;
    return true;
  }

 private:
  int peakDbm_ = -128;
  uint32_t sentAtMs_ = 0;
};
