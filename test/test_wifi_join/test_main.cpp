// Unit tests for joining Wi-Fi in lib/WifiLogic/WifiJoin: the setup hotspot, power
// saving, the names and the network list. They run on the PC: pio test -e native

#include <string.h>
#include <unity.h>

#include "WifiJoin.h"

void setUp() {}
void tearDown() {}

struct FakeScan {
  const char* names[6];
  int rssi[6];
  bool lock[6];
};

static int scanRssi(void* context, uint8_t i) {
  return static_cast<FakeScan*>(context)->rssi[i];
}

static bool scanNamed(void* context, uint8_t i) {
  return static_cast<FakeScan*>(context)->names[i][0] != '\0';
}

static bool scanSameName(void* context, uint8_t a, uint8_t b) {
  FakeScan* scan = static_cast<FakeScan*>(context);
  return strcmp(scan->names[a], scan->names[b]) == 0;
}

static void test_networks_strongest_first_each_name_once() {
  FakeScan scan = { { "Cafe", "Home", "", "Home", "Office", "Cafe" },
                    { -80, -70, -40, -58, -65, -75 },
                    { false, true, true, true, true, false } };
  NetworkList list = { 6, scanRssi, scanNamed, scanSameName, &scan };
  uint8_t order[WIFI_NETS_MAX];
  TEST_ASSERT_EQUAL_UINT8(3, orderNetworks(list, order, WIFI_NETS_MAX));
  TEST_ASSERT_EQUAL_UINT8(3, order[0]);  // Home at -58, not the hidden one at -40
  TEST_ASSERT_EQUAL_UINT8(4, order[1]);  // Office
  TEST_ASSERT_EQUAL_UINT8(5, order[2]);  // Cafe at -75
  TEST_ASSERT_EQUAL_UINT8(2, orderNetworks(list, order, 2));
}

static const uint32_t SECOND = 1000UL;

static const uint32_t MINUTE = 60 * SECOND;

// Runs the join rules from `from` to `to` in 1 second steps with the same input.
// @return the first action that is not WIFI_DO_NOTHING, and its time in *at
static WifiAction runUntilAction(WifiJoin& join, WifiInput in, uint32_t from, uint32_t to, uint32_t* at) {
  for (uint32_t t = from; t - from <= to - from; t += SECOND) {
    in.nowMs = t;
    WifiAction action = join.update(in);
    if (action != WIFI_DO_NOTHING) {
      if (at) *at = t;
      return action;
    }
  }
  return WIFI_DO_NOTHING;
}

static WifiInput input(uint32_t nowMs, bool hasLogin, bool connected) {
  WifiInput in;
  in.nowMs = nowMs;
  in.hasLogin = hasLogin;
  in.connected = connected;
  return in;
}

// ---------------------------------------------------------------------------
// Joining and the hotspot
// ---------------------------------------------------------------------------

static void test_first_start_opens_the_hotspot_and_keeps_it() {
  WifiJoin join;
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, join.update(input(0, false, false)));
  TEST_ASSERT_EQUAL(WIFI_STATE_HOTSPOT, join.state());
  // No network to try: it stays open, with no tries
  TEST_ASSERT_EQUAL(WIFI_DO_NOTHING, runUntilAction(join, input(0, false, false), SECOND, 60 * MINUTE, nullptr));
}

static void test_joins_the_saved_network() {
  WifiJoin join;
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, join.update(input(0, true, false)));
  TEST_ASSERT_EQUAL(WIFI_DO_NOTHING, join.update(input(5 * SECOND, true, false)));
  TEST_ASSERT_EQUAL(WIFI_DO_CAME_ONLINE, join.update(input(8 * SECOND, true, true)));
  TEST_ASSERT_EQUAL(WIFI_STATE_ONLINE, join.state());
  TEST_ASSERT_EQUAL(WIFI_DO_NOTHING, join.update(input(9 * SECOND, true, true)));
}

static void test_hotspot_after_3_minutes_without_joining() {
  WifiJoin join;
  join.update(input(0, true, false));
  uint32_t at = 0;
  // The join starts again every 30 seconds
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, runUntilAction(join, input(0, true, false), SECOND, 3 * MINUTE, &at));
  TEST_ASSERT_EQUAL_UINT32(30 * SECOND, at);
  uint32_t lastJoin = at;
  WifiAction action;
  do {
    action = runUntilAction(join, input(0, true, false), lastJoin + SECOND, 4 * MINUTE, &at);
    lastJoin = at;
  } while (action == WIFI_DO_JOIN);
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, action);
  TEST_ASSERT_EQUAL_UINT32(3 * MINUTE, at);
}

static void test_router_back_within_3_minutes_does_not_open_the_hotspot() {
  WifiJoin join;
  join.update(input(0, true, false));
  join.update(input(SECOND, true, true));  // online
  // The router restarts: 2.5 minutes with no link
  for (uint32_t t = 10 * SECOND; t <= 160 * SECOND; t += SECOND) {
    TEST_ASSERT_NOT_EQUAL(WIFI_DO_OPEN_HOTSPOT, join.update(input(t, true, false)));
  }
  TEST_ASSERT_EQUAL(WIFI_STATE_JOINING, join.state());
  TEST_ASSERT_EQUAL(WIFI_DO_CAME_ONLINE, join.update(input(161 * SECOND, true, true)));
}

static void test_hotspot_tries_the_network_every_5_minutes() {
  WifiJoin join;
  join.update(input(0, true, false));
  uint32_t at = 0;
  WifiAction action;
  uint32_t t = SECOND;
  do {
    action = runUntilAction(join, input(0, true, false), t, 10 * MINUTE, &at);
    t = at + SECOND;
  } while (action == WIFI_DO_JOIN);
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, action);
  uint32_t opened = at;

  // 5 minutes later it tries, and gives up after 20 seconds
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, runUntilAction(join, input(0, true, false), opened + SECOND, opened + 6 * MINUTE, &at));
  TEST_ASSERT_EQUAL_UINT32(opened + 5 * MINUTE, at);
  TEST_ASSERT_EQUAL(WIFI_STATE_RETRYING, join.state());
  uint32_t tried = at;
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, runUntilAction(join, input(0, true, false), tried + SECOND, tried + MINUTE, &at));
  TEST_ASSERT_EQUAL_UINT32(tried + 20 * SECOND, at);

  // The next try joins: the hotspot stays closed
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, runUntilAction(join, input(0, true, false), at + SECOND, at + 6 * MINUTE, &at));
  TEST_ASSERT_EQUAL(WIFI_DO_CAME_ONLINE, join.update(input(at + 4 * SECOND, true, true)));
  TEST_ASSERT_EQUAL(WIFI_DO_NOTHING, runUntilAction(join, input(0, true, true), at + 5 * SECOND, at + 60 * MINUTE, nullptr));
}

static void test_no_try_while_a_phone_is_on_the_hotspot() {
  WifiJoin join;
  join.openHotspot();
  join.update(input(0, true, true));
  TEST_ASSERT_EQUAL(WIFI_STATE_HOTSPOT, join.state());
  WifiInput phone = input(0, true, false);
  phone.hotspotPhones = 1;
  TEST_ASSERT_EQUAL(WIFI_DO_NOTHING, runUntilAction(join, phone, SECOND, 20 * MINUTE, nullptr));
  // 5 minutes after the phone leaves it tries
  uint32_t at = 0;
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, runUntilAction(join, input(0, true, false), 20 * MINUTE + SECOND, 30 * MINUTE, &at));
  TEST_ASSERT_EQUAL_UINT32(25 * MINUTE, at);
}

static void test_phone_that_stays_holds_tries_back_30_minutes() {
  WifiJoin join;
  join.openHotspot();
  join.update(input(0, true, true));
  WifiInput phone = input(0, true, false);
  phone.hotspotPhones = 1;
  uint32_t at = 0;
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, runUntilAction(join, phone, SECOND, 40 * MINUTE, &at));
  TEST_ASSERT_EQUAL_UINT32(30 * MINUTE, at);
  // The try fails, the hotspot opens again, and the phone holds it back another 30 minutes
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, runUntilAction(join, phone, at + SECOND, at + MINUTE, &at));
  uint32_t reopened = at;
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, runUntilAction(join, phone, reopened + SECOND, reopened + 40 * MINUTE, &at));
  TEST_ASSERT_EQUAL_UINT32(reopened + 30 * MINUTE, at);
}

static void test_new_network_is_tried_at_once() {
  WifiJoin join;
  join.update(input(0, false, false));  // first start: hotspot
  join.loginChanged();
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, join.update(input(MINUTE, true, false)));
  TEST_ASSERT_EQUAL(WIFI_STATE_RETRYING, join.state());
  TEST_ASSERT_EQUAL(WIFI_DO_CAME_ONLINE, join.update(input(MINUTE + 6 * SECOND, true, true)));

  // A wrong password: back to the hotspot after 20 seconds, so it can be fixed
  WifiJoin wrong;
  wrong.update(input(0, false, false));
  wrong.loginChanged();
  wrong.update(input(SECOND, true, false));
  uint32_t at = 0;
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, runUntilAction(wrong, input(0, true, false), 2 * SECOND, MINUTE, &at));
  TEST_ASSERT_EQUAL_UINT32(21 * SECOND, at);
}

static void test_button_opens_the_hotspot_while_online() {
  WifiJoin join;
  join.update(input(0, true, false));
  join.update(input(SECOND, true, true));
  join.openHotspot();
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, join.update(input(2 * SECOND, true, true)));
  TEST_ASSERT_EQUAL(WIFI_STATE_HOTSPOT, join.state());
}

static void test_radio_off_and_on_again() {
  WifiJoin join;
  join.update(input(0, true, false));
  join.update(input(SECOND, true, true));
  WifiInput off = input(2 * SECOND, true, true);
  off.radioWanted = false;
  TEST_ASSERT_EQUAL(WIFI_DO_TURN_OFF, join.update(off));
  TEST_ASSERT_EQUAL(WIFI_STATE_OFF, join.state());
  off.nowMs = 3 * SECOND;
  off.connected = false;
  TEST_ASSERT_EQUAL(WIFI_DO_NOTHING, join.update(off));
  join.openHotspot();  // asked while off: dropped, the radio stays off
  TEST_ASSERT_EQUAL(WIFI_DO_NOTHING, join.update(off));
  TEST_ASSERT_EQUAL(WIFI_DO_JOIN, join.update(input(10 * MINUTE, true, false)));
}

static void test_join_gives_up_across_the_millis_wrap() {
  WifiJoin join;
  uint32_t start = 0xFFFFFFFFUL - 60 * SECOND;
  join.update(input(start, true, false));
  uint32_t at = 0;
  WifiAction action;
  uint32_t t = start + SECOND;
  do {
    action = runUntilAction(join, input(0, true, false), t, start + 4 * MINUTE, &at);
    t = at + SECOND;
  } while (action == WIFI_DO_JOIN);
  TEST_ASSERT_EQUAL(WIFI_DO_OPEN_HOTSPOT, action);
  TEST_ASSERT_EQUAL_UINT32(start + 3 * MINUTE, at);
}

// ---------------------------------------------------------------------------
// Power saving
// ---------------------------------------------------------------------------

static void test_power_saving_off_keeps_the_radio_on() {
  PowerSaver saver(false);
  TEST_ASSERT_TRUE(saver.radioWanted(0, true, true, false));
  TEST_ASSERT_TRUE(saver.radioWanted(60 * MINUTE, true, true, false));
}

static void test_power_saving_needs_a_network_first() {
  PowerSaver saver(true);
  TEST_ASSERT_TRUE(saver.radioWanted(0, false, true, false));  // not set up yet: the hotspot stays
}

static void test_power_saving_with_gps_wakes_only_on_the_button() {
  PowerSaver saver(true);
  TEST_ASSERT_FALSE(saver.radioWanted(0, true, true, false));
  saver.wake(MINUTE);
  TEST_ASSERT_TRUE(saver.radioWanted(MINUTE, true, true, false));
  TEST_ASSERT_TRUE(saver.radioWanted(10 * MINUTE + MINUTE - SECOND, true, true, false));
  TEST_ASSERT_FALSE(saver.radioWanted(11 * MINUTE, true, true, false));
}

static void test_power_saving_without_gps_wakes_for_ntp() {
  PowerSaver saver(true);
  TEST_ASSERT_TRUE(saver.radioWanted(0, true, false, false));  // no GPS time: on for NTP
  TEST_ASSERT_TRUE(saver.radioWanted(20 * SECOND, true, false, false));
  TEST_ASSERT_FALSE(saver.radioWanted(25 * SECOND, true, false, true));  // NTP gave the time: off
  TEST_ASSERT_FALSE(saver.radioWanted(29 * MINUTE, true, false, false));
  TEST_ASSERT_TRUE(saver.radioWanted(30 * MINUTE, true, false, false));  // 30 minutes after the last wake up
  // No luck with NTP: off after 2 minutes, back 30 minutes after that wake up started
  TEST_ASSERT_TRUE(saver.radioWanted(31 * MINUTE + 59 * SECOND, true, false, false));
  TEST_ASSERT_FALSE(saver.radioWanted(32 * MINUTE, true, false, false));
  TEST_ASSERT_TRUE(saver.radioWanted(60 * MINUTE, true, false, false));
  // The GPS gets the time back during a wake up: off at once
  TEST_ASSERT_FALSE(saver.radioWanted(60 * MINUTE + SECOND, true, true, false));
}

// ---------------------------------------------------------------------------
// Names and text
// ---------------------------------------------------------------------------

static void test_names_and_password() {
  const uint8_t mac[6] = { 0x24, 0x6F, 0x28, 0x01, 0x1A, 0x2B };
  char buf[32];
  formatHotspotName(buf, sizeof(buf), mac);
  TEST_ASSERT_EQUAL_STRING("gps-clock-setup-1A2B", buf);
  formatHostName(buf, sizeof(buf), mac);
  TEST_ASSERT_EQUAL_STRING("gps-clock-1a2b", buf);
  formatHotspotPassword(buf, sizeof(buf), 4817265);
  TEST_ASSERT_EQUAL_STRING("04817265", buf);
  formatHotspotPassword(buf, sizeof(buf), 0xFFFFFFFFUL);
  TEST_ASSERT_EQUAL_STRING("94967295", buf);
}

static void test_html_escape() {
  char buf[64];
  TEST_ASSERT_EQUAL_UINT32(9, htmlEscape(buf, sizeof(buf), "Home 2.4G"));
  TEST_ASSERT_EQUAL_STRING("Home 2.4G", buf);
  htmlEscape(buf, sizeof(buf), "Tom & Jerry's <\"net\">");
  TEST_ASSERT_EQUAL_STRING("Tom &amp; Jerry&#39;s &lt;&quot;net&quot;&gt;", buf);
  char small[7];
  htmlEscape(small, sizeof(small), "ab&cd");  // "ab&amp;" needs 8 bytes with its end mark
  TEST_ASSERT_EQUAL_STRING("ab", small);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_networks_strongest_first_each_name_once);
  RUN_TEST(test_first_start_opens_the_hotspot_and_keeps_it);
  RUN_TEST(test_joins_the_saved_network);
  RUN_TEST(test_hotspot_after_3_minutes_without_joining);
  RUN_TEST(test_router_back_within_3_minutes_does_not_open_the_hotspot);
  RUN_TEST(test_hotspot_tries_the_network_every_5_minutes);
  RUN_TEST(test_no_try_while_a_phone_is_on_the_hotspot);
  RUN_TEST(test_phone_that_stays_holds_tries_back_30_minutes);
  RUN_TEST(test_new_network_is_tried_at_once);
  RUN_TEST(test_button_opens_the_hotspot_while_online);
  RUN_TEST(test_radio_off_and_on_again);
  RUN_TEST(test_join_gives_up_across_the_millis_wrap);
  RUN_TEST(test_power_saving_off_keeps_the_radio_on);
  RUN_TEST(test_power_saving_needs_a_network_first);
  RUN_TEST(test_power_saving_with_gps_wakes_only_on_the_button);
  RUN_TEST(test_power_saving_without_gps_wakes_for_ntp);
  RUN_TEST(test_names_and_password);
  RUN_TEST(test_html_escape);
  return UNITY_END();
}
