#pragma once

#include <stdint.h>

// Timing-application link, not just USB bus presence. A valid host command
// (ZRound %C&, %I&, %F&) marks the application connected. Both disconnect
// signals are debounced so a brief glitch never drops a live connection:
// - USB bus absent (no SOF) continuously for kUnplugMs.
// - USB TX buffer nearly full continuously for kStallMs: the host has stopped
//   reading the periodic %T frames, e.g. the COM port was closed.
class IdLapHostLink {
 public:
  static constexpr uint32_t kUnplugMs = 1000;
  static constexpr uint32_t kStallMs = 1000;

  void command() {
    linked_ = true;
    unplugged_ = false;
    stalled_ = false;
  }

  bool update(uint32_t nowMs, bool usbPlugged, bool txFull) {
    if (expired(!usbPlugged, nowMs, &unplugged_, &unpluggedSinceMs_, kUnplugMs))
      linked_ = false;
    if (expired(txFull, nowMs, &stalled_, &stalledSinceMs_, kStallMs))
      linked_ = false;
    return linked_;
  }

 private:
  static bool expired(bool active, uint32_t nowMs, bool* tracking,
                      uint32_t* sinceMs, uint32_t limitMs) {
    if (!active) {
      *tracking = false;
      return false;
    }
    if (!*tracking) {
      *tracking = true;
      *sinceMs = nowMs;
      return false;
    }
    return static_cast<uint32_t>(nowMs - *sinceMs) >= limitMs;
  }

  bool linked_ = false;
  bool unplugged_ = false;
  bool stalled_ = false;
  uint32_t unpluggedSinceMs_ = 0;
  uint32_t stalledSinceMs_ = 0;
};
