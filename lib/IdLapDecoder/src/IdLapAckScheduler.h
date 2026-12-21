#pragma once

#include <IdLapPaket.h>
#include <stdint.h>

// Main-loop only. Coalesce acknowledgements for the same physical crossing
// and defer TX until the incoming detection queue has drained.
class IdLapAckScheduler {
 public:
  bool request(const IdLapPaketV1& packet, uint32_t nowMs) {
    if (packet.id == 0) return false;
    Entry* available = nullptr;
    for (auto& entry : entries_) {
      if (entry.id == packet.id && entry.nonce == packet.nonceBoot &&
          entry.sequence == packet.urutan) {
        if (entry.pending || nowMs - entry.changedAtMs < kRepeatMs) return false;
        entry.pending = true;
        ++pendingCount_;
        entry.changedAtMs = nowMs;
        return true;
      }
      if (!entry.pending && (!available || entry.id == 0 ||
          (available->id != 0 && nowMs - entry.changedAtMs > nowMs - available->changedAtMs))) {
        available = &entry;
      }
    }
    if (!available) return false;
    available->id = packet.id;
    available->nonce = packet.nonceBoot;
    available->sequence = packet.urutan;
    available->changedAtMs = nowMs;
    available->pending = true;
    ++pendingCount_;
    return true;
  }

  bool take(uint32_t nowMs, uint32_t lastRxMs, bool rxPending,
            uint8_t frame[IDLAP_UKURAN_PAKET]) {
    if (pendingCount_ == 0 || rxPending || frame == nullptr || nowMs - lastRxMs < kQuietMs ||
        (sent_ && nowMs - lastSentMs_ < kSpacingMs)) return false;
    Entry* oldest = nullptr;
    for (auto& entry : entries_) {
      if (!entry.pending) continue;
      if (nowMs - entry.changedAtMs > IDLAP_MAKSIMUM_DELAY_US / 1000) {
        entry.pending = false;
        --pendingCount_;
        continue;
      }
      if (!oldest || nowMs - entry.changedAtMs > nowMs - oldest->changedAtMs)
        oldest = &entry;
    }
    if (!oldest) return false;
    if (!idLapBuatPaketAck(oldest->id, oldest->nonce, oldest->sequence, frame)) return false;
    oldest->pending = false;
    --pendingCount_;
    oldest->changedAtMs = nowMs;
    lastSentMs_ = nowMs;
    sent_ = true;
    return true;
  }

 private:
  static constexpr uint32_t kQuietMs = 4;
  static constexpr uint32_t kSpacingMs = 3;
  static constexpr uint32_t kRepeatMs = 20;
  struct Entry {
    uint32_t id = 0;
    uint32_t changedAtMs = 0;
    uint16_t nonce = 0;
    uint16_t sequence = 0;
    bool pending = false;
  };
  Entry entries_[64]{};
  uint32_t lastSentMs_ = 0;
  uint8_t pendingCount_ = 0;
  bool sent_ = false;
};
