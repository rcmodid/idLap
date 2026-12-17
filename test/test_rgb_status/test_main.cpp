#include <unity.h>
#include <IdLapRgbStatus.h>
#include <IdLapDecoder.h>
#include <IdLapPaket.h>

void test_usb_base_color_tracks_host_without_detection() {
  IdLapRgbStatus status;
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(0, false));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(1, true));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(2, false));
}

void test_detection_overrides_both_usb_states_and_restores_latest_state() {
  IdLapRgbStatus status;
  status.detect(100);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(100, false));
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(249, true));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(250, true));
  status.detect(300);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(449, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(450, false));
}

void test_retrigger_extends_pulse_and_timer_wrap_is_safe() {
  IdLapRgbStatus status;
  status.detect(0xfffffff0U);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(0x20, true));
  status.detect(0x30);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(0xc5, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(0xc6, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(0xffffffffU, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(0x30, false));
}

void test_only_accepted_packets_can_retrigger_status() {
  IdLapRgbStatus status;
  IdLapDecoder decoder;
  IdLapDecoderEvent event;
  uint8_t packet[IDLAP_UKURAN_PAKET];
  idLapBuatPaket(12345, 5, 1, packet);
  if (decoder.receive(packet, sizeof(packet), 0, 100, &event)) status.detect(100);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(100, false));
  if (decoder.receive(packet, sizeof(packet), 100000, 200, &event)) status.detect(200);
  packet[4] ^= 1;
  if (decoder.receive(packet, sizeof(packet), 100001, 201, &event)) status.detect(201);
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(250, false));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_usb_base_color_tracks_host_without_detection);
  RUN_TEST(test_detection_overrides_both_usb_states_and_restores_latest_state);
  RUN_TEST(test_retrigger_extends_pulse_and_timer_wrap_is_safe);
  RUN_TEST(test_only_accepted_packets_can_retrigger_status);
  return UNITY_END();
}
