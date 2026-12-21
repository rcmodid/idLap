#include "IdLapDecoder.h"

#include <IdLapPaket.h>
#include <IdLapZRound.h>

bool IdLapDecoder::receive(const uint8_t* data, size_t size, int64_t timestampUs,
                          uint32_t nowMs, IdLapDecoderEvent* event, IdLapPaketV1* received) {
  if (received) *received = {};
  if (event == nullptr || timestampUs < 0) return false;
  IdLapPaketV1 packet = {};
  IdLapDecoderEvent result;
  if (!idLapBacaPaket(data, size, &packet) || packet.tipe == IDLAP_TIPE_ACK_LINTASAN) return false;
  const int64_t correctedUs = timestampUs - idLapDelayPengirimanUs(packet);
  if (!idLapFormatZRoundLap(packet.id, correctedUs, result.frame,
                           sizeof(result.frame))) return false;
  if (received) *received = packet;
  if (!duplicates_.terima(packet)) return false;
  result.id = packet.id;
  result.timestampUs = correctedUs;
  *event = result;
  lastId_ = packet.id;
  ++count_;
  triggeredAtMs_ = nowMs;
  pulseActive_ = true;
  return true;
}

IdLapDecoderOutputs IdLapDecoder::outputs(uint32_t nowMs) {
  const uint32_t elapsed = nowMs - triggeredAtMs_;
  if (pulseActive_ && elapsed >= 500) pulseActive_ = false;
  IdLapDecoderOutputs result;
  result.blueLed = pulseActive_;
  result.gateLed = pulseActive_;
  result.buzzer = pulseActive_ && elapsed < 80;
  return result;
}
