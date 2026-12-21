#pragma once

#include <atomic>
#include <stdint.h>

enum class IdLapTransport : uint8_t { None, Usb, Bluetooth, WebSocket, Tcp };

// A token identifies one specific connection, including across reconnects.
// Only the successful claimant may publish or release its session.
class IdLapTransportSession {
 public:
  uint32_t claim(IdLapTransport mode) {
    if (mode == IdLapTransport::None) return 0;
    const uint32_t token = (sequence_.fetch_add(1) << 3) | static_cast<uint32_t>(mode);
    uint32_t expected = 0;
    return owner_.compare_exchange_strong(expected, token) ? token : 0;
  }
  uint32_t current() const { return owner_.load(); }
  bool owns(uint32_t token) const { return token != 0 && current() == token; }
  void release(uint32_t token) {
    if (token != 0) owner_.compare_exchange_strong(token, 0);
  }
  static IdLapTransport mode(uint32_t token) {
    return static_cast<IdLapTransport>(token & 7U);
  }
 private:
  std::atomic<uint32_t> owner_{0};
  std::atomic<uint32_t> sequence_{0};
};

extern IdLapTransportSession idLapTransportSession;
