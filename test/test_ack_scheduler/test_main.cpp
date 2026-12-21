#include <unity.h>
#include <IdLapAckScheduler.h>
#include <IdLapPaket.h>

void test_ten_interleaved_transponders_queue_one_ack_each() {
  IdLapAckScheduler scheduler;
  for (uint8_t copy = 0; copy < 6; ++copy) {
    for (uint32_t id = 1001; id <= 1010; ++id) {
      IdLapPaketV1 packet{};
      packet.id = id;
      packet.nonceBoot = 15;
      packet.urutan = 9;
      TEST_ASSERT_EQUAL(copy == 0, scheduler.request(packet, 100));
    }
  }
  uint8_t frame[IDLAP_UKURAN_PAKET]{};
  TEST_ASSERT_FALSE(scheduler.take(104, 100, true, frame));
  TEST_ASSERT_FALSE(scheduler.take(103, 100, false, frame));
  bool seen[10]{};
  for (uint8_t i = 0; i < 10; ++i) {
    const uint32_t now = 104 + i * 3;
    TEST_ASSERT_TRUE(scheduler.take(now, 100, false, frame));
    IdLapPaketV1 ack{};
    TEST_ASSERT_TRUE(idLapBacaPaket(frame, sizeof(frame), &ack));
    TEST_ASSERT_EQUAL_UINT8(IDLAP_TIPE_ACK_LINTASAN, ack.tipe);
    TEST_ASSERT_TRUE(ack.id >= 1001 && ack.id <= 1010);
    TEST_ASSERT_FALSE(seen[ack.id - 1001]);
    seen[ack.id - 1001] = true;
    TEST_ASSERT_FALSE(scheduler.take(now + 1, 100, false, frame));
  }
  TEST_ASSERT_FALSE(scheduler.take(150, 100, false, frame));
}

void test_retry_can_request_again_after_throttle() {
  IdLapAckScheduler scheduler;
  IdLapPaketV1 packet{};
  packet.id = 1234;
  packet.nonceBoot = 1;
  packet.urutan = 2;
  uint8_t frame[IDLAP_UKURAN_PAKET]{};
  TEST_ASSERT_TRUE(scheduler.request(packet, 10));
  TEST_ASSERT_TRUE(scheduler.take(14, 10, false, frame));
  TEST_ASSERT_FALSE(scheduler.request(packet, 15));
  TEST_ASSERT_TRUE(scheduler.request(packet, 45));
  TEST_ASSERT_FALSE(scheduler.take(48, 45, false, frame));
  TEST_ASSERT_TRUE(scheduler.take(49, 45, false, frame));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_ten_interleaved_transponders_queue_one_ack_each);
  RUN_TEST(test_retry_can_request_again_after_throttle);
  return UNITY_END();
}
