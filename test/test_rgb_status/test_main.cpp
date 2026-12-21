#include <unity.h>
#include <IdLapHostLink.h>
#include <IdLapRgbStatus.h>
#include <IdLapTransportSession.h>
#include <IdLapDecoder.h>
#include <IdLapPaket.h>

void test_usb_base_color_tracks_host_without_detection() {
  IdLapRgbStatus status;
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(0, false));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(1, true));
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(2, false));
}

void test_detection_overrides_both_usb_states_and_restores_latest_state() {
  IdLapRgbStatus status;
  status.detect(100);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(100, false));
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(299, true));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(300, true));
  status.detect(200);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(399, false));
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(400, false));
}

void test_disconnected_red_blinks_and_connected_stays_dim_white() {
  IdLapRgbStatus status;
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(0, false));
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(499, false));
  TEST_ASSERT_EQUAL_HEX32(0x000000, status.color(500, false));
  TEST_ASSERT_EQUAL_HEX32(0x000000, status.color(999, false));
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(1000, false));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(500, true));
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(1000, true));
}

void test_retrigger_extends_pulse_and_timer_wrap_is_safe() {
  IdLapRgbStatus status;
  status.detect(0xfffffff0U);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(0x20, true));
  status.detect(0x30);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(0xf7, false));
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(0xf8, false));
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(0xffffffffU, false));
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(0x30, false));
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
  TEST_ASSERT_EQUAL_HEX32(0x100000, status.color(300, false));
}

void test_usb_bus_alone_is_not_an_app_connection() {
  IdLapHostLink link;
  TEST_ASSERT_FALSE(link.update(0, true, false));
  TEST_ASSERT_FALSE(link.update(5000, true, true));
}

void test_host_command_connects_until_usb_unplugged_for_debounce() {
  IdLapHostLink link;
  link.command(10);
  TEST_ASSERT_TRUE(link.update(10, true, false));
  TEST_ASSERT_TRUE(link.update(60000, true, true));
  TEST_ASSERT_TRUE(link.update(60001, false, false));
  TEST_ASSERT_TRUE(link.update(61000, false, false));
  TEST_ASSERT_FALSE(link.update(61001, false, false));
  TEST_ASSERT_FALSE(link.update(61002, true, true));
  link.command(61003);
  TEST_ASSERT_TRUE(link.update(61003, true, false));
}

void test_periodic_tx_progress_keeps_app_connected() {
  IdLapHostLink link;
  link.command(0);
  for (uint32_t t = 0; t < 20000; t += 500) {
    TEST_ASSERT_TRUE(link.update(t, true, true));
    TEST_ASSERT_TRUE(link.update(t + 250, false, false));
    TEST_ASSERT_TRUE(link.update(t + 499, true, false));
  }
}

void test_tx_stall_recovers_without_new_handshake() {
  IdLapHostLink link;
  link.command(100);
  TEST_ASSERT_TRUE(link.update(100, true, false));
  TEST_ASSERT_TRUE(link.update(3099, true, false));
  TEST_ASSERT_FALSE(link.update(3100, true, false));
  TEST_ASSERT_FALSE(link.update(3200, true, false));
  TEST_ASSERT_TRUE(link.update(3300, true, true));
  TEST_ASSERT_TRUE(link.update(3799, true, false));
}

void test_timers_are_wrap_safe() {
  IdLapHostLink link;
  link.command(0xfffffe00U);
  TEST_ASSERT_TRUE(link.update(0x000009b7U, true, false));
  TEST_ASSERT_FALSE(link.update(0x000009b8U, true, false));
  TEST_ASSERT_TRUE(link.update(0x000009b9U, true, true));
}

void test_exclusive_session_and_stale_release() {
  IdLapTransportSession session;
  const auto usb = session.claim(IdLapTransport::Usb);
  TEST_ASSERT_NOT_EQUAL(0, usb);
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::Bluetooth));
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::WebSocket));
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::Usb));
  session.release(usb);
  const auto ble = session.claim(IdLapTransport::Bluetooth);
  TEST_ASSERT_NOT_EQUAL(0, ble);
  session.release(usb);
  TEST_ASSERT_TRUE(session.owns(ble));
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::WebSocket));
  session.release(ble);
  const auto ws = session.claim(IdLapTransport::WebSocket);
  TEST_ASSERT_NOT_EQUAL(0, ws);
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::Bluetooth));
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::Usb));
  session.release(ws);
  TEST_ASSERT_EQUAL(0, session.current());
  const auto wsAgain = session.claim(IdLapTransport::WebSocket);
  TEST_ASSERT_NOT_EQUAL(ws, wsAgain);
  session.release(ws);
  TEST_ASSERT_TRUE(session.owns(wsAgain));
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::Tcp));
  session.release(wsAgain);
  const auto tcp = session.claim(IdLapTransport::Tcp);
  TEST_ASSERT_NOT_EQUAL(0, tcp);
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::Usb));
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::Bluetooth));
  TEST_ASSERT_EQUAL(0, session.claim(IdLapTransport::WebSocket));
  session.release(tcp);
  TEST_ASSERT_EQUAL(0, session.current());
}

void test_color_follows_transport_and_detection() {
  IdLapRgbStatus status;
  TEST_ASSERT_EQUAL_HEX32(0x030303, status.color(0, IdLapTransport::Usb));
  TEST_ASSERT_EQUAL_HEX32(0x000003, status.color(0, IdLapTransport::Bluetooth));
  TEST_ASSERT_EQUAL_HEX32(0x030300, status.color(0, IdLapTransport::WebSocket));
  status.detect(10);
  TEST_ASSERT_EQUAL_HEX32(0x00ff00, status.color(11, IdLapTransport::Bluetooth));
  TEST_ASSERT_EQUAL_HEX32(0x030300, status.color(210, IdLapTransport::WebSocket));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_exclusive_session_and_stale_release);
  RUN_TEST(test_color_follows_transport_and_detection);
  RUN_TEST(test_usb_base_color_tracks_host_without_detection);
  RUN_TEST(test_detection_overrides_both_usb_states_and_restores_latest_state);
  RUN_TEST(test_retrigger_extends_pulse_and_timer_wrap_is_safe);
  RUN_TEST(test_disconnected_red_blinks_and_connected_stays_dim_white);
  RUN_TEST(test_only_accepted_packets_can_retrigger_status);
  RUN_TEST(test_usb_bus_alone_is_not_an_app_connection);
  RUN_TEST(test_host_command_connects_until_usb_unplugged_for_debounce);
  RUN_TEST(test_periodic_tx_progress_keeps_app_connected);
  RUN_TEST(test_tx_stall_recovers_without_new_handshake);
  RUN_TEST(test_timers_are_wrap_safe);
  return UNITY_END();
}
