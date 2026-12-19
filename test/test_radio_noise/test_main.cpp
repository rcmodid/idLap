#include <unity.h>
#include <RadioNoise.h>

void test_noise_uses_peak_and_resets_each_window() {
  RadioNoise noise;
  uint8_t level = 0;
  noise.record(-100);
  noise.record(-80);
  noise.record(-90);
  TEST_ASSERT_FALSE(noise.take(4999, &level));
  TEST_ASSERT_TRUE(noise.take(5000, &level));
  TEST_ASSERT_EQUAL_UINT8(50, level);
  TEST_ASSERT_FALSE(noise.take(9999, &level));
  TEST_ASSERT_TRUE(noise.take(10000, &level));
  TEST_ASSERT_EQUAL_UINT8(255, level);
}

void test_noise_clamps_and_ignores_invalid_metadata() {
  RadioNoise noise;
  uint8_t level = 0;
  noise.record(0);
  noise.record(-128);
  noise.record(127);
  TEST_ASSERT_TRUE(noise.take(5000, &level));
  TEST_ASSERT_EQUAL_UINT8(255, level);
  noise.record(-100);
  TEST_ASSERT_TRUE(noise.take(10000, &level));
  TEST_ASSERT_EQUAL_UINT8(0, level);
  noise.record(-55);
  TEST_ASSERT_TRUE(noise.take(15000, &level));
  TEST_ASSERT_EQUAL_UINT8(100, level);
}

void test_noise_schedule_handles_millis_wrap() {
  RadioNoise noise;
  uint8_t level = 0;
  TEST_ASSERT_TRUE(noise.take(UINT32_MAX - 1000, &level));
  noise.record(-80);
  TEST_ASSERT_FALSE(noise.take(3998, &level));
  TEST_ASSERT_TRUE(noise.take(3999, &level));
  TEST_ASSERT_EQUAL_UINT8(50, level);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_noise_uses_peak_and_resets_each_window);
  RUN_TEST(test_noise_clamps_and_ignores_invalid_metadata);
  RUN_TEST(test_noise_schedule_handles_millis_wrap);
  return UNITY_END();
}
