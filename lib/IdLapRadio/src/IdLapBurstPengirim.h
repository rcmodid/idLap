#pragma once

#include <stdint.h>

#include <IdLapPaket.h>

class IdLapBurstPengirim {
 public:
  bool mulaiEvent(uint32_t id, uint16_t nonceBoot, uint32_t nowUs);
  bool ambilPaket(uint32_t nowUs, uint8_t hasil[IDLAP_UKURAN_PAKET]);
  void konfirmasiKirim();
  void terimaAck(const IdLapPaketV1& paket);
  bool aktif() const { return aktif_; }

 private:
  uint16_t urutan_ = 0;
  uint32_t id_ = 0;
  uint16_t nonceBoot_ = 0;
  uint8_t percobaan_ = 0;
  uint32_t mulaiUs_ = 0;
  uint32_t terakhirUs_ = 0;
  bool aktif_ = false;
  bool ackDiterima_ = false;
  bool menungguKonfirmasi_ = false;
};
