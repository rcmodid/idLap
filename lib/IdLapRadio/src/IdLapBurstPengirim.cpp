#include "IdLapBurstPengirim.h"

namespace {
constexpr uint8_t kJumlahPaketLegacy = 3;
constexpr uint32_t kJadwalUlangUs[] = {15000, 45000, 100000, 180000, 300000, 450000, 600000};
constexpr uint8_t kJumlahPaketPerEvent = kJumlahPaketLegacy + sizeof(kJadwalUlangUs) / sizeof(kJadwalUlangUs[0]);
constexpr uint32_t kJedaMinimumUlangUs = 10000;
constexpr uint32_t kJitterUlangUs = 8000;

uint32_t retryJitterUs(uint32_t id, uint16_t nonce, uint16_t sequence, uint8_t retry) {
  // Independent timing for cars entering the same IR gate at the same instant.
  uint32_t mixed = id * 2654435761U ^ (static_cast<uint32_t>(nonce) << 16) ^
                   sequence ^ (static_cast<uint32_t>(retry) * 2246822519U);
  mixed ^= mixed >> 16;
  mixed *= 0x7feb352dU;
  mixed ^= mixed >> 15;
  return mixed % (kJitterUlangUs + 1);
}
}

bool IdLapBurstPengirim::mulaiEvent(uint32_t id, uint16_t nonceBoot, uint32_t nowUs) {
  if (aktif_ || id < IDLAP_ID_MINIMUM || id > IDLAP_ID_MAKSIMUM) return false;
  id_ = id;
  nonceBoot_ = nonceBoot;
  ++urutan_;
  if (urutan_ == 0) ++urutan_;
  percobaan_ = 0;
  mulaiUs_ = nowUs;
  terakhirUs_ = nowUs;
  aktif_ = true;
  ackDiterima_ = false;
  menungguKonfirmasi_ = false;
  return true;
}

bool IdLapBurstPengirim::ambilPaket(uint32_t nowUs, uint8_t hasil[IDLAP_UKURAN_PAKET]) {
  if (!aktif_ || menungguKonfirmasi_ || hasil == nullptr) return false;
  const uint32_t elapsedUs = nowUs - mulaiUs_;
  if (elapsedUs > IDLAP_MAKSIMUM_DELAY_US) {
    aktif_ = false;
    return false;
  }
  if (percobaan_ < kJumlahPaketLegacy) {
    if (!idLapBuatPaket(id_, nonceBoot_, urutan_, hasil)) return false;
  } else {
    const uint8_t retry = percobaan_ - kJumlahPaketLegacy;
    const uint32_t dueUs = kJadwalUlangUs[retry] + retryJitterUs(id_, nonceBoot_, urutan_, retry);
    if (elapsedUs < dueUs || nowUs - terakhirUs_ < kJedaMinimumUlangUs) return false;
    if (!idLapBuatPaketUlang(id_, nonceBoot_, urutan_, elapsedUs, hasil)) return false;
  }
  terakhirUs_ = nowUs;
  menungguKonfirmasi_ = true;
  return true;
}

void IdLapBurstPengirim::konfirmasiKirim() {
  if (!aktif_ || !menungguKonfirmasi_) return;
  menungguKonfirmasi_ = false;
  if (++percobaan_ == kJumlahPaketPerEvent ||
      (ackDiterima_ && percobaan_ >= kJumlahPaketLegacy)) aktif_ = false;
}

void IdLapBurstPengirim::terimaAck(const IdLapPaketV1& paket) {
  if (!aktif_ || paket.tipe != IDLAP_TIPE_ACK_LINTASAN || paket.id != id_ ||
      paket.nonceBoot != nonceBoot_ || paket.urutan != urutan_) return;
  ackDiterima_ = true;
  if (!menungguKonfirmasi_ && percobaan_ >= kJumlahPaketLegacy) aktif_ = false;
}
