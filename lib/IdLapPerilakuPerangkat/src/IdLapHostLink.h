#pragma once

#include <stdint.h>

// Timing-application link, not just USB bus presence. A valid host command
// (ZRound %C&, %I&, %F&) marks the application connected. The link drops when
// the USB bus is gone, or when the host stops reading decoder output (the
// periodic %T frames stay pending) for kStallMs: closing the COM port in the
// application stops the host from draining the TX buffer.
class IdLapHostLink {
 public:
  static constexpr uint32_t kStallMs = 2000;

  void command() {
    linked_ = true;
    stalled_ = false;
  }

  bool update(uint32_t nowMs, bool usbPlugged, bool txPending) {
    if (!usbPlugged) {
      linked_ = false;
      stalled_ = false;
    } else if (!txPending) {
      stalled_ = false;
    } else if (!stalled_) {
      stalled_ = true;
      stalledSinceMs_ = nowMs;
    } else if (static_cast<uint32_t>(nowMs - stalledSinceMs_) >= kStallMs) {
      linked_ = false;
    }
    return linked_;
  }

 private:
  bool linked_ = false;
  bool stalled_ = false;
  uint32_t stalledSinceMs_ = 0;
};
