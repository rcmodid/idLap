#include <unity.h>
#include <IdLapBurstPengirim.h>
#include <IdLapPaket.h>

void test_legacy_packets_then_spaced_retries_same_sequence() {
  IdLapBurstPengirim sender;
  const uint32_t start = 100000;
  TEST_ASSERT_TRUE(sender.mulaiEvent(1001, 0x1234, start));
  uint8_t bytes[IDLAP_UKURAN_PAKET] = {};
  IdLapPaketV1 packet{};
  for (uint8_t i = 0; i < 3; ++i) {
    TEST_ASSERT_TRUE(sender.ambilPaket(start + i * 1000, bytes));
    TEST_ASSERT_TRUE(idLapBacaPaket(bytes, sizeof(bytes), &packet));
    TEST_ASSERT_EQUAL_UINT8(IDLAP_TIPE_EVENT_LINTASAN, packet.tipe);
    TEST_ASSERT_EQUAL_UINT16(1, packet.urutan);
    TEST_ASSERT_EQUAL_UINT16(0, packet.flags);
    sender.konfirmasiKirim();
  }
  const uint32_t retries[] = {15000, 45000, 100000, 180000, 300000, 450000, 600000};
  for (uint32_t offset : retries) {
    TEST_ASSERT_FALSE(sender.ambilPaket(start + offset - 1, bytes));
    TEST_ASSERT_TRUE(sender.ambilPaket(start + offset + 8000, bytes));
    TEST_ASSERT_TRUE(idLapBacaPaket(bytes, sizeof(bytes), &packet));
    TEST_ASSERT_EQUAL_UINT8(IDLAP_TIPE_ULANG_LINTASAN, packet.tipe);
    TEST_ASSERT_EQUAL_UINT32(1001, packet.id);
    TEST_ASSERT_EQUAL_HEX16(0x1234, packet.nonceBoot);
    TEST_ASSERT_EQUAL_UINT16(1, packet.urutan);
    TEST_ASSERT_EQUAL_UINT32(offset + 8000, idLapDelayPengirimanUs(packet));
    sender.konfirmasiKirim();
  }
  TEST_ASSERT_FALSE(sender.aktif());
  TEST_ASSERT_TRUE(sender.mulaiEvent(1001, 0x1234, start + 1000000));
  TEST_ASSERT_TRUE(sender.ambilPaket(start + 1000000, bytes));
  TEST_ASSERT_TRUE(idLapBacaPaket(bytes, sizeof(bytes), &packet));
  TEST_ASSERT_EQUAL_UINT16(2, packet.urutan);
}

void test_failed_submission_and_micros_rollover() {
  IdLapBurstPengirim sender;
  const uint32_t start = 0xfffffff0U;
  uint8_t bytes[IDLAP_UKURAN_PAKET] = {};
  TEST_ASSERT_TRUE(sender.mulaiEvent(123, 1, start));
  TEST_ASSERT_TRUE(sender.ambilPaket(start, bytes));
  sender.konfirmasiKirim(); // A synchronous send failure must also complete the attempt.
  TEST_ASSERT_TRUE(sender.ambilPaket(start + 1000, bytes));
  sender.konfirmasiKirim();
  TEST_ASSERT_TRUE(sender.ambilPaket(start + 2000, bytes));
  sender.konfirmasiKirim();
  TEST_ASSERT_FALSE(sender.ambilPaket(start + 14999, bytes));
  TEST_ASSERT_TRUE(sender.ambilPaket(start + 23000, bytes));
  sender.konfirmasiKirim();
  TEST_ASSERT_FALSE(sender.ambilPaket(start + 700000, bytes));
  TEST_ASSERT_FALSE(sender.aktif());
}

void test_ack_stops_retries_but_preserves_initial_legacy_packets() {
  IdLapBurstPengirim sender;
  uint8_t bytes[IDLAP_UKURAN_PAKET] = {};
  IdLapPaketV1 ack{};
  TEST_ASSERT_TRUE(sender.mulaiEvent(123, 1, 0));
  TEST_ASSERT_TRUE(sender.ambilPaket(0, bytes));
  TEST_ASSERT_TRUE(idLapBuatPaketAck(123, 1, 1, bytes));
  TEST_ASSERT_TRUE(idLapBacaPaket(bytes, sizeof(bytes), &ack));
  sender.terimaAck(ack);
  sender.konfirmasiKirim();
  TEST_ASSERT_TRUE(sender.ambilPaket(1000, bytes));
  sender.konfirmasiKirim();
  TEST_ASSERT_TRUE(sender.ambilPaket(2000, bytes));
  sender.konfirmasiKirim();
  TEST_ASSERT_FALSE(sender.aktif());
  TEST_ASSERT_FALSE(sender.ambilPaket(15000, bytes));
}

void test_simultaneous_transponders_spread_delayed_retries() {
  IdLapBurstPengirim first, second;
  TEST_ASSERT_TRUE(first.mulaiEvent(1001, 42, 0));
  TEST_ASSERT_TRUE(second.mulaiEvent(1002, 43, 0));
  uint8_t frame[IDLAP_UKURAN_PAKET]{};
  for (uint32_t now = 0; now < 3000; now += 1000) {
    TEST_ASSERT_TRUE(first.ambilPaket(now, frame));
    TEST_ASSERT_TRUE(second.ambilPaket(now, frame));
    first.konfirmasiKirim();
    second.konfirmasiKirim();
  }
  uint32_t firstAt = 0, secondAt = 0;
  for (uint32_t now = 15000; now <= 23000; ++now) {
    if (!firstAt && first.ambilPaket(now, frame)) firstAt = now;
    if (!secondAt && second.ambilPaket(now, frame)) secondAt = now;
  }
  TEST_ASSERT_NOT_EQUAL(0, firstAt);
  TEST_ASSERT_NOT_EQUAL(0, secondAt);
  TEST_ASSERT_NOT_EQUAL(firstAt, secondAt);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_simultaneous_transponders_spread_delayed_retries);
  RUN_TEST(test_ack_stops_retries_but_preserves_initial_legacy_packets);
  RUN_TEST(test_legacy_packets_then_spaced_retries_same_sequence);
  RUN_TEST(test_failed_submission_and_micros_rollover);
  return UNITY_END();
}
