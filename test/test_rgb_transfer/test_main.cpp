#include <unity.h>
#include <IdLapRgbTransferState.h>

void test_busy_channel_does_not_consume_the_pending_color() {
  IdLapRgbTransferState state;
  state.wrote(0x030303, 1000);
  TEST_ASSERT_FALSE(state.canWrite(0x00ff00, 1500, false));
  TEST_ASSERT_TRUE(state.canWrite(0x00ff00, 1600, true));
  state.wrote(0x00ff00, 1600);
  TEST_ASSERT_FALSE(state.canWrite(0x00ff00, 2000, true));
}

void test_reset_time_is_respected_before_replacing_a_color() {
  IdLapRgbTransferState state;
  state.wrote(0x00ff00, 1000);
  TEST_ASSERT_FALSE(state.canWrite(0x030303, 1299, true));
  TEST_ASSERT_TRUE(state.canWrite(0x030303, 1300, true));
}

void test_reset_gate_survives_micros_wrap() {
  IdLapRgbTransferState state;
  state.wrote(0x00ff00, 0xfffffff0U);
  TEST_ASSERT_FALSE(state.canWrite(0x030303, 0x11b, true));
  TEST_ASSERT_TRUE(state.canWrite(0x030303, 0x11c, true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_busy_channel_does_not_consume_the_pending_color);
  RUN_TEST(test_reset_time_is_respected_before_replacing_a_color);
  RUN_TEST(test_reset_gate_survives_micros_wrap);
  return UNITY_END();
}
