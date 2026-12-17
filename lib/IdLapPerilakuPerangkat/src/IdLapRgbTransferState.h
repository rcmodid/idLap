#pragma once

#include <stdint.h>

class IdLapRgbTransferState {
 public:
  bool canWrite(uint32_t rgb, uint32_t nowUs, bool channelIdle) const {
    return channelIdle && rgb != previous_ &&
           static_cast<uint32_t>(nowUs - writtenAtUs_) >= 300;
  }
  void wrote(uint32_t rgb, uint32_t nowUs) {
    previous_ = rgb;
    writtenAtUs_ = nowUs;
  }

 private:
  uint32_t previous_ = 0xffffffffU;
  uint32_t writtenAtUs_ = 0;
};
