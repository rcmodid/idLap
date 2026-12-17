#include <unity.h>
#include <IdLapHostLink.h>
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
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(299, true));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(300, true));
  status.detect(200);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(399, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(400, false));
}

void test_disconnected_red_blinks_and_connected_stays_dim_white() {
  IdLapRgbStatus status;
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(0, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(499, false));
  TEST_ASSERT_EQUAL_HEX32(0x000000, status.color(500, false));
  TEST_ASSERT_EQUAL_HEX32(0x000000, status.color(999, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(1000, false));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(500, true));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(1000, true));
}

void test_retrigger_extends_pulse_and_timer_wrap_is_safe() {
  IdLapRgbStatus status;
  status.detect(0xfffffff0U);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(0x20, true));
  status.detect(0x30);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(0xf7, false));
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(0xf8, false));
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
  TEST_ASSERT_EQUAL_HEX32(0xff0000, status.color(300, false));
}

void test_usb_bus_alone_is_not_an_app_connection() {
  IdLapHostLink link;
  TEST_ASSERT_FALSE(link.update(0, true, false));
  TEST_ASSERT_FALSE(link.update(5000, true, false));
}

void test_host_command_connects_until_usb_unplugged_for_debounce() {
  IdLapHostLink link;
  link.command();
  TEST_ASSERT_TRUE(link.update(10, true, false));
  TEST_ASSERT_TRUE(link.update(60000, true, false));
  TEST_ASSERT_TRUE(link.update(60001, false, false));
  TEST_ASSERT_TRUE(link.update(61000, false, false));
  TEST_ASSERT_FALSE(link.update(61001, false, false));
  TEST_ASSERT_FALSE(link.update(61002, true, false));
}

void test_brief_usb_glitches_keep_connection() {
  IdLapHostLink link;
  link.command();
  for (uint32_t t = 0; t < 20000; t += 100) {
    TEST_ASSERT_TRUE(link.update(t, false, false));       // SOF glitch...
    TEST_ASSERT_TRUE(link.update(t + 50, true, false));   // ...recovers.
  }
}

void test_full_tx_buffer_drops_connection_after_stall() {
  IdLapHostLink link;
  link.command();
  TEST_ASSERT_TRUE(link.update(100, true, true));
  TEST_ASSERT_TRUE(link.update(150, true, false));  // Drained: stall resets.
  TEST_ASSERT_TRUE(link.update(200, true, true));
  TEST_ASSERT_TRUE(link.update(1199, true, true));
  TEST_ASSERT_FALSE(link.update(1200, true, true));
  TEST_ASSERT_FALSE(link.update(1300, true, false));
  link.command();  // App reconnects with a new handshake.
  TEST_ASSERT_TRUE(link.update(1400, true, true));
}

void test_stall_timer_is_wrap_safe() {
  IdLapHostLink link;
  link.command();
  TEST_ASSERT_TRUE(link.update(0xfffffe00U, true, true));
  TEST_ASSERT_TRUE(link.update(0x000001e7U, true, true));
  TEST_ASSERT_FALSE(link.update(0x000001e8U, true, true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_usb_base_color_tracks_host_without_detection);
  RUN_TEST(test_detection_overrides_both_usb_states_and_restores_latest_state);
  RUN_TEST(test_retrigger_extends_pulse_and_timer_wrap_is_safe);
  RUN_TEST(test_disconnected_red_blinks_and_connected_stays_dim_white);
  RUN_TEST(test_only_accepted_packets_can_retrigger_status);
  RUN_TEST(test_usb_bus_alone_is_not_an_app_connection);
  RUN_TEST(test_host_command_connects_until_usb_unplugged_for_debounce);
  RUN_TEST(test_brief_usb_glitches_keep_connection);
  RUN_TEST(test_full_tx_buffer_drops_connection_after_stall);
  RUN_TEST(test_stall_timer_is_wrap_safe);
  return UNITY_END();
}
