#pragma once

#include <stdint.h>

// A valid timing-app command establishes a session. Periodic USB TX progress
// keeps it active; a stalled connection can recover without a new handshake.
// Only a sustained loss of the USB bus discards the session.
class IdLapHostLink {
 public:
  static constexpr uint32_t kUnplugMs = 1000;
  static constexpr uint32_t kStallMs = 3000;

  void command(uint32_t nowMs) {
    session_ = true;
    unplugged_ = false;
    active_ = true;
    lastProgressMs_ = nowMs;
  }

  bool update(uint32_t nowMs, bool usbPlugged, bool txProgress) {
    if (usbPlugged || txProgress) {
      unplugged_ = false;
    } else if (!unplugged_) {
      unplugged_ = true;
      unpluggedSinceMs_ = nowMs;
    } else if (static_cast<uint32_t>(nowMs - unpluggedSinceMs_) >= kUnplugMs) {
      session_ = false;
      active_ = false;
    }
    if (session_ && txProgress) {
      active_ = true;
      lastProgressMs_ = nowMs;
    }
    if (active_ && static_cast<uint32_t>(nowMs - lastProgressMs_) >= kStallMs)
      active_ = false;
    return session_ && active_;
  }

 private:
  bool session_ = false;
  bool active_ = false;
  bool unplugged_ = false;
  uint32_t unpluggedSinceMs_ = 0;
  uint32_t lastProgressMs_ = 0;
};
