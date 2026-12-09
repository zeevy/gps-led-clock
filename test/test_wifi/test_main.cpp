// Unit tests for the Wi-Fi board logic in lib/WifiLogic: joining and the setup hotspot,
// power saving, the saved settings and the time zone rules.
// They run on the PC: pio test -e native

#include <math.h>
#include <stddef.h>
#include <string.h>
#include <unity.h>

#include "Events.h"
#include "Settings.h"
#include "TimeZone.h"
#include "WifiJoin.h"

void setUp() {}
void tearDown() {}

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

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

// Version 1 as saved: position 12.9716, 77.5946; alarm days 9837 and 9800; reminder day 9836;
// network "Home 2.4G" with password "secret123". Never change these bytes: every later
// firmware must still load them.
static const uint8_t SETTINGS_V1[144] = {
  0x43, 0x47, 0x90, 0x00, 0xAC, 0x8B, 0x4F, 0x41, 0x6F, 0x30, 0x9B, 0x42, 0x6D, 0x26, 0xFF, 0xFF,
  0x48, 0x26, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x6C, 0x26, 0xFF, 0xFF,
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x48, 0x6F, 0x6D, 0x65,
  0x20, 0x32, 0x2E, 0x34, 0x47, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x73, 0x65, 0x63,
  0x72, 0x65, 0x74, 0x31, 0x32, 0x33, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// What firmware of #27 steps 2 to 4 saved from address 16 on every board: 4 alarm days,
// 8 reminder days and the position. It is not a settings struct.
static const uint8_t STEP_4_LAYOUT[32] = {
  0x6D, 0x26, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xAC, 0x8B, 0x4F, 0x41, 0x6F, 0x30, 0x9B, 0x42,
};

static void assertVersion2Defaults(const Settings& s) {
  TEST_ASSERT_EQUAL_STRING("", s.zoneName);
  TEST_ASSERT_EQUAL_STRING("IST-5:30", s.zoneRule);
  TEST_ASSERT_EQUAL_UINT32(NO_PIN, s.webPin);
  TEST_ASSERT_EQUAL_UINT8(10, s.dayBrightness);
  TEST_ASSERT_EQUAL_UINT8(5, s.nightBrightness);
  TEST_ASSERT_EQUAL_UINT8(1, s.brightnessMode);
  TEST_ASSERT_EQUAL_UINT8(21, s.nightStartHour);
  TEST_ASSERT_EQUAL_UINT8(7, s.nightEndHour);
  TEST_ASSERT_EQUAL_UINT8(0, s.hourlyChime);
  TEST_ASSERT_EQUAL_UINT8(0, s.powerSaving);
  TEST_ASSERT_EQUAL_UINT16(150, s.infoEverySeconds);
  TEST_ASSERT_EQUAL_STRING("HELLO", s.welcomeText);
}

// The defaults as src/Storage.cpp makes them: the built in ones and the config.h values
static Settings configDefaults() {
  Settings d;
  settingsDefaults(&d);
  strcpy(d.zoneRule, "IST-5:30");
  strcpy(d.welcomeText, "HELLO");
  d.alarmCount = 1;  // the config.h lists
  d.alarms[0] = { 6, 30, MONDAY_TO_FRIDAY };
  d.reminderCount = 1;
  d.reminders[0] = { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" };
  return d;
}

// The lists of configDefaults(): with alarms false, only the reminders are checked
static void assertDefaultLists(const Settings& s, bool alarms = true) {
  if (alarms) {
    TEST_ASSERT_EQUAL_UINT8(1, s.alarmCount);
    TEST_ASSERT_EQUAL_UINT8(6, s.alarms[0].hour);
    TEST_ASSERT_EQUAL_UINT8(30, s.alarms[0].minute);
    TEST_ASSERT_EQUAL_HEX8(MONDAY_TO_FRIDAY, s.alarms[0].days);
  }
  TEST_ASSERT_EQUAL_UINT8(1, s.reminderCount);
  TEST_ASSERT_EQUAL_HEX8(YEARLY, s.reminders[0].repeat);
  TEST_ASSERT_EQUAL_STRING("CHRISTMAS", s.reminders[0].text);
}

static void assertDefaults(const Settings& s) {
  TEST_ASSERT_TRUE(isnan(s.latitude));
  TEST_ASSERT_TRUE(isnan(s.longitude));
  for (uint8_t i = 0; i < SETTINGS_MAX_ALARMS; i++) TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.alarmDoneDays[i]);
  for (uint8_t i = 0; i < SETTINGS_MAX_REMINDERS; i++) TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.reminderClearedDays[i]);
  TEST_ASSERT_EQUAL_STRING("", s.wifiName);
  TEST_ASSERT_EQUAL_STRING("", s.wifiPassword);
  TEST_ASSERT_EQUAL_UINT16(SETTINGS_MAGIC, s.magic);
  TEST_ASSERT_EQUAL_UINT16(sizeof(Settings), s.size);
  assertVersion2Defaults(s);
  TEST_ASSERT_EQUAL_UINT8(0, s.haOn);
  TEST_ASSERT_EQUAL_UINT16(HA_DEFAULT_PORT, s.haPort);
  TEST_ASSERT_EQUAL_STRING("", s.haHost);
}

static void test_settings_layout_never_moves() {
  TEST_ASSERT_EQUAL_UINT32(0, offsetof(Settings, magic));
  TEST_ASSERT_EQUAL_UINT32(2, offsetof(Settings, size));
  TEST_ASSERT_EQUAL_UINT32(4, offsetof(Settings, latitude));
  TEST_ASSERT_EQUAL_UINT32(8, offsetof(Settings, longitude));
  TEST_ASSERT_EQUAL_UINT32(12, offsetof(Settings, alarmDoneDays));
  TEST_ASSERT_EQUAL_UINT32(28, offsetof(Settings, reminderClearedDays));
  TEST_ASSERT_EQUAL_UINT32(44, offsetof(Settings, wifiName));
  TEST_ASSERT_EQUAL_UINT32(77, offsetof(Settings, wifiPassword));
  TEST_ASSERT_EQUAL_UINT32(142, offsetof(Settings, spare1));
  TEST_ASSERT_EQUAL_UINT32(144, offsetof(Settings, zoneName));
  TEST_ASSERT_EQUAL_UINT32(176, offsetof(Settings, zoneRule));
  TEST_ASSERT_EQUAL_UINT32(224, offsetof(Settings, webPin));
  TEST_ASSERT_EQUAL_UINT32(228, offsetof(Settings, dayBrightness));
  TEST_ASSERT_EQUAL_UINT32(229, offsetof(Settings, nightBrightness));
  TEST_ASSERT_EQUAL_UINT32(230, offsetof(Settings, brightnessMode));
  TEST_ASSERT_EQUAL_UINT32(231, offsetof(Settings, nightStartHour));
  TEST_ASSERT_EQUAL_UINT32(232, offsetof(Settings, nightEndHour));
  TEST_ASSERT_EQUAL_UINT32(233, offsetof(Settings, hourlyChime));
  TEST_ASSERT_EQUAL_UINT32(234, offsetof(Settings, powerSaving));
  TEST_ASSERT_EQUAL_UINT32(236, offsetof(Settings, infoEverySeconds));
  TEST_ASSERT_EQUAL_UINT32(238, offsetof(Settings, welcomeText));
  TEST_ASSERT_EQUAL_UINT32(271, offsetof(Settings, spare3));
  TEST_ASSERT_EQUAL_UINT32(272, offsetof(Settings, alarmCount));
  TEST_ASSERT_EQUAL_UINT32(273, offsetof(Settings, reminderCount));
  TEST_ASSERT_EQUAL_UINT32(274, offsetof(Settings, alarms));
  TEST_ASSERT_EQUAL_UINT32(298, offsetof(Settings, reminders));
  TEST_ASSERT_EQUAL_UINT32(634, offsetof(Settings, spare4));
  TEST_ASSERT_EQUAL_UINT32(636, offsetof(Settings, pins));
  TEST_ASSERT_EQUAL_UINT32(643, offsetof(Settings, spare5));
  TEST_ASSERT_EQUAL_UINT32(644, offsetof(Settings, haOn));
  TEST_ASSERT_EQUAL_UINT32(645, offsetof(Settings, spare6));
  TEST_ASSERT_EQUAL_UINT32(646, offsetof(Settings, haPort));
  TEST_ASSERT_EQUAL_UINT32(648, offsetof(Settings, haHost));
  TEST_ASSERT_EQUAL_UINT32(712, offsetof(Settings, haUser));
  TEST_ASSERT_EQUAL_UINT32(776, offsetof(Settings, haPassword));
  TEST_ASSERT_EQUAL_UINT32(840, sizeof(Settings));
}

static void test_settings_defaults_and_blank_storage() {
  Settings s = configDefaults();
  assertDefaults(s);

  uint8_t blank[256];
  memset(blank, 0xFF, sizeof(blank));
  TEST_ASSERT_FALSE(settingsFromBytes(blank, sizeof(blank), configDefaults(), &s));
  assertDefaults(s);

  TEST_ASSERT_FALSE(settingsFromBytes(STEP_4_LAYOUT, sizeof(STEP_4_LAYOUT), configDefaults(), &s));
  assertDefaults(s);
}

static void test_settings_version_1_loads() {
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(SETTINGS_V1, sizeof(SETTINGS_V1), configDefaults(), &s));
  TEST_ASSERT_EQUAL_FLOAT(12.9716f, s.latitude);
  TEST_ASSERT_EQUAL_FLOAT(77.5946f, s.longitude);
  TEST_ASSERT_EQUAL_UINT16(9837, s.alarmDoneDays[0]);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.alarmDoneDays[1]);
  TEST_ASSERT_EQUAL_UINT16(9800, s.alarmDoneDays[2]);
  TEST_ASSERT_EQUAL_UINT16(9836, s.reminderClearedDays[0]);
  TEST_ASSERT_EQUAL_STRING("Home 2.4G", s.wifiName);
  TEST_ASSERT_EQUAL_STRING("secret123", s.wifiPassword);

  assertVersion2Defaults(s);  // version 1 had none of these

  // Saved again, the version 1 part is the same bytes. Only the size is new.
  settingsStamp(&s);
  TEST_ASSERT_EQUAL_UINT16(sizeof(Settings), s.size);
  TEST_ASSERT_EQUAL_MEMORY(SETTINGS_V1 + 4, reinterpret_cast<const uint8_t*>(&s) + 4, sizeof(SETTINGS_V1) - 4);
}

static void test_settings_shorter_older_copy_keeps_new_defaults() {
  // A copy that ends after the reminder days (as if the Wi-Fi fields came later)
  uint8_t older[256];
  memset(older, 0xFF, sizeof(older));
  memcpy(older, SETTINGS_V1, 44);
  older[2] = 44;
  older[3] = 0;
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(older, sizeof(older), configDefaults(), &s));
  TEST_ASSERT_EQUAL_FLOAT(12.9716f, s.latitude);
  TEST_ASSERT_EQUAL_UINT16(9836, s.reminderClearedDays[0]);
  TEST_ASSERT_EQUAL_STRING("", s.wifiName);  // the 0xFF bytes after its end are not read
  TEST_ASSERT_EQUAL_UINT16(sizeof(Settings), s.size);
}

static void test_settings_newer_longer_copy_loads_known_fields() {
  // After going back to older firmware: a newer, longer copy
  uint8_t newer[512];
  memset(newer, 0x5A, sizeof(newer));
  memcpy(newer, SETTINGS_V1, sizeof(SETTINGS_V1));
  newer[2] = 300 & 0xFF;
  newer[3] = 300 >> 8;
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(newer, sizeof(newer), configDefaults(), &s));
  TEST_ASSERT_EQUAL_STRING("Home 2.4G", s.wifiName);
  TEST_ASSERT_EQUAL_UINT16(sizeof(Settings), s.size);
}

static void test_settings_bad_sizes_and_missing_end_marks() {
  Settings s;
  uint8_t copy[144];
  memcpy(copy, SETTINGS_V1, sizeof(copy));
  TEST_ASSERT_FALSE(settingsFromBytes(copy, 100, configDefaults(), &s));  // says 144, but only 100 bytes are there
  assertDefaults(s);
  copy[2] = 3;
  TEST_ASSERT_FALSE(settingsFromBytes(copy, sizeof(copy), configDefaults(), &s));
  TEST_ASSERT_FALSE(settingsFromBytes(copy, 2, configDefaults(), &s));

  memcpy(copy, SETTINGS_V1, sizeof(copy));
  for (size_t i = 0; i < WIFI_NAME_SIZE; i++) copy[offsetof(Settings, wifiName) + i] = 'A';
  for (size_t i = 0; i < WIFI_PASSWORD_SIZE; i++) copy[offsetof(Settings, wifiPassword) + i] = 'B';
  TEST_ASSERT_TRUE(settingsFromBytes(copy, sizeof(copy), configDefaults(), &s));
  TEST_ASSERT_EQUAL_UINT32(32, strlen(s.wifiName));
  TEST_ASSERT_EQUAL_UINT32(64, strlen(s.wifiPassword));
}

static void test_settings_values_out_of_range_take_the_defaults() {
  Settings bad = configDefaults();
  bad.webPin = 1000000;
  bad.dayBrightness = 16;
  bad.nightBrightness = 200;
  bad.brightnessMode = 3;
  bad.nightStartHour = 24;
  bad.nightEndHour = 99;
  bad.hourlyChime = 2;
  bad.powerSaving = 7;
  bad.infoEverySeconds = 29;
  memset(bad.zoneName, 'Z', ZONE_NAME_SIZE);       // no end mark
  memset(bad.welcomeText, 'W', WELCOME_TEXT_SIZE);  // no end mark
  memset(bad.zoneRule, 0, ZONE_RULE_SIZE);          // empty rule
  settingsStamp(&bad);
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(reinterpret_cast<const uint8_t*>(&bad), sizeof(bad), configDefaults(), &s));
  TEST_ASSERT_EQUAL_UINT32(NO_PIN, s.webPin);
  TEST_ASSERT_EQUAL_UINT8(10, s.dayBrightness);
  TEST_ASSERT_EQUAL_UINT8(5, s.nightBrightness);
  TEST_ASSERT_EQUAL_UINT8(1, s.brightnessMode);
  TEST_ASSERT_EQUAL_UINT8(21, s.nightStartHour);
  TEST_ASSERT_EQUAL_UINT8(7, s.nightEndHour);
  TEST_ASSERT_EQUAL_UINT8(0, s.hourlyChime);
  TEST_ASSERT_EQUAL_UINT8(0, s.powerSaving);
  TEST_ASSERT_EQUAL_UINT16(150, s.infoEverySeconds);
  TEST_ASSERT_EQUAL_STRING("", s.zoneName);  // an empty rule takes the default zone, name and rule
  TEST_ASSERT_EQUAL_STRING("IST-5:30", s.zoneRule);
  TEST_ASSERT_EQUAL_UINT32(32, strlen(s.welcomeText));

  bad.infoEverySeconds = 3601;
  bad.webPin = 999999;
  TEST_ASSERT_TRUE(settingsFromBytes(reinterpret_cast<const uint8_t*>(&bad), sizeof(bad), configDefaults(), &s));
  TEST_ASSERT_EQUAL_UINT16(150, s.infoEverySeconds);
  TEST_ASSERT_EQUAL_UINT32(999999, s.webPin);
}

static void test_keys_of_the_brightness_modes_and_reminder_repeats() {
  const char* const modes[] = { "hours", "sun", "ldr" };
  for (uint8_t mode = 0; mode < BRIGHTNESS_MODES; mode++) {
    TEST_ASSERT_EQUAL_STRING(modes[mode], brightnessModeKey(mode));
    TEST_ASSERT_EQUAL_UINT8(mode, brightnessModeFromKey(modes[mode]));
  }
  TEST_ASSERT_EQUAL_STRING("sun", brightnessModeKey(BRIGHTNESS_MODES));
  TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_MODES, brightnessModeFromKey("Sun"));
  TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_MODES, brightnessModeFromKey(""));

  TEST_ASSERT_EQUAL_STRING("once", reminderRepeatKey(ONCE));
  TEST_ASSERT_EQUAL_STRING("monthly", reminderRepeatKey(MONTHLY));
  TEST_ASSERT_EQUAL_STRING("yearly", reminderRepeatKey(YEARLY));
  TEST_ASSERT_EQUAL_STRING("days", reminderRepeatKey(MONDAY | THURSDAY));
  TEST_ASSERT_EQUAL_STRING("days", reminderRepeatKey(0x83));
  uint8_t repeat = 0xFF;
  const uint8_t repeats[] = { ONCE, MONTHLY, YEARLY, 0 };
  const char* const keys[] = { "once", "monthly", "yearly", "days" };
  for (uint8_t i = 0; i < 4; i++) {
    TEST_ASSERT_TRUE(reminderRepeatFromKey(keys[i], &repeat));
    TEST_ASSERT_EQUAL_UINT8(repeats[i], repeat);
  }
  TEST_ASSERT_FALSE(reminderRepeatFromKey("weekly", &repeat));
  TEST_ASSERT_FALSE(reminderRepeatFromKey("Once", &repeat));
}

static void test_valid_wifi_login() {
  TEST_ASSERT_TRUE(validWifiLogin("Home", ""));  // an open network
  TEST_ASSERT_TRUE(validWifiLogin("Home", "12345678"));
  TEST_ASSERT_TRUE(validWifiLogin("12345678901234567890123456789012", "secret123"));  // 32 bytes
  TEST_ASSERT_FALSE(validWifiLogin("123456789012345678901234567890123", "secret123"));
  TEST_ASSERT_FALSE(validWifiLogin("", "secret123"));
  TEST_ASSERT_FALSE(validWifiLogin("Home", "1234567"));  // WPA2 needs 8 or more
  char longest[64];
  memset(longest, 'x', 63);
  longest[63] = '\0';
  TEST_ASSERT_TRUE(validWifiLogin("Home", longest));
  char hex[65];
  memset(hex, 'a', 64);
  hex[64] = '\0';
  TEST_ASSERT_TRUE(validWifiLogin("Home", hex));  // 64 hex digits: the key itself
  hex[10] = 'g';
  TEST_ASSERT_FALSE(validWifiLogin("Home", hex));
}

// ---------------------------------------------------------------------------
// Time zones. The expected offsets come from the IANA zone database (Python zoneinfo).
// ---------------------------------------------------------------------------

static void test_zone_without_daylight_saving() {
  setZoneRule("IST-5:30");  // Asia/Kolkata
  TEST_ASSERT_EQUAL_INT32(19800, zoneOffsetSeconds(849960000));  // 2026-12-07 12:00 UTC
  setZoneRule("");
  TEST_ASSERT_EQUAL_INT32(0, zoneOffsetSeconds(849960000));
}

static void test_zones_with_daylight_saving() {
  setZoneRule("AEST-10AEDT,M10.1.0,M4.1.0/3");  // Australia/Sydney
  TEST_ASSERT_EQUAL_INT32(39600, zoneOffsetSeconds(849960000));  // December: UTC+11
  TEST_ASSERT_EQUAL_INT32(36000, zoneOffsetSeconds(835358400));  // June: UTC+10
  TEST_ASSERT_EQUAL_INT32(39600, zoneOffsetSeconds(828633599));  // 2026-04-05 02:59:59 local, summer time
  TEST_ASSERT_EQUAL_INT32(36000, zoneOffsetSeconds(828633600));  // one second later the clock goes back

  setZoneRule("GMT0BST,M3.5.0/1,M10.5.0");  // Europe/London
  TEST_ASSERT_EQUAL_INT32(0, zoneOffsetSeconds(821793600));     // January
  TEST_ASSERT_EQUAL_INT32(3600, zoneOffsetSeconds(837432000));  // July
  TEST_ASSERT_EQUAL_INT32(0, zoneOffsetSeconds(828061199));     // 2026-03-29 00:59:59 UTC
  TEST_ASSERT_EQUAL_INT32(3600, zoneOffsetSeconds(828061200));  // 01:00 UTC: 02:00 summer time

  setZoneRule("EST5EDT,M3.2.0,M11.1.0");  // America/New_York
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(821793600));
  TEST_ASSERT_EQUAL_INT32(-14400, zoneOffsetSeconds(837432000));
}

// West of UTC the first hours of 2000 are still 1999-12-31 in local time
static void test_zone_west_of_utc_on_the_first_day_of_2000() {
  setZoneRule("EST5EDT,M3.2.0,M11.1.0");  // America/New_York
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(0));      // 1999-12-31 19:00 local
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(17999));  // 23:59:59 local
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(18000));  // local midnight
  setZoneRule("PST8PDT,M3.2.0,M11.1.0");  // America/Los_Angeles
  TEST_ASSERT_EQUAL_INT32(-28800, zoneOffsetSeconds(0));
}

static void test_zones_with_odd_offsets() {
  setZoneRule("<+1030>-10:30<+11>-11,M10.1.0,M4.1.0");  // Australia/Lord_Howe: 30 minutes of summer time
  TEST_ASSERT_EQUAL_INT32(39600, zoneOffsetSeconds(849960000));
  TEST_ASSERT_EQUAL_INT32(37800, zoneOffsetSeconds(835358400));
  setZoneRule("<+1245>-12:45<+1345>,M9.5.0/2:45,M4.1.0/3:45");  // Pacific/Chatham
  TEST_ASSERT_EQUAL_INT32(49500, zoneOffsetSeconds(849960000));
  TEST_ASSERT_EQUAL_INT32(45900, zoneOffsetSeconds(835358400));
}

// A version 2 copy: everything up to spare3. Its alarm and reminder lists were config.h only.
static void test_settings_version_2_takes_the_default_lists() {
  Settings v2 = configDefaults();
  strcpy(v2.wifiName, "Home");
  v2.webPin = 482913;
  v2.alarmDoneDays[0] = 9837;
  settingsStamp(&v2);
  const uint16_t V2_SIZE = 272;
  uint8_t bytes[1008];
  memset(bytes, 0x5A, sizeof(bytes));  // what follows it is not read
  memcpy(bytes, &v2, V2_SIZE);
  bytes[2] = V2_SIZE & 0xFF;
  bytes[3] = V2_SIZE >> 8;
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(bytes, sizeof(bytes), configDefaults(), &s));
  TEST_ASSERT_EQUAL_STRING("Home", s.wifiName);
  TEST_ASSERT_EQUAL_UINT32(482913, s.webPin);
  TEST_ASSERT_EQUAL_UINT16(9837, s.alarmDoneDays[0]);  // still the day of the same first alarm
  assertDefaultLists(s);
}

static Settings loadCopy(Settings saved) {
  settingsStamp(&saved);
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(reinterpret_cast<const uint8_t*>(&saved), sizeof(saved), configDefaults(), &s));
  return s;
}

static Settings savedLists() {
  Settings saved = configDefaults();
  saved.alarmCount = 2;
  saved.alarms[0] = { 5, 0, EVERY_DAY | ALARM_OFF };
  saved.alarms[1] = { 7, 0, SUNDAY };
  saved.reminderCount = 2;
  saved.reminders[1] = { MONTHLY, 0, 31, 0, 8, 0, 0, "RENT" };
  return saved;
}

// A version 3 copy: everything up to spare4. It had no pins, so each is the board's own.
static void test_settings_version_3_keeps_the_board_pins() {
  Settings v3 = savedLists();
  strcpy(v3.wifiName, "Home");
  settingsStamp(&v3);
  const uint16_t V3_SIZE = 636;
  uint8_t bytes[1008];
  memset(bytes, 0x05, sizeof(bytes));  // what follows it is not read: 5 would be a pin
  memcpy(bytes, &v3, V3_SIZE);
  bytes[2] = V3_SIZE & 0xFF;
  bytes[3] = V3_SIZE >> 8;
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(bytes, sizeof(bytes), configDefaults(), &s));
  TEST_ASSERT_EQUAL_STRING("Home", s.wifiName);
  TEST_ASSERT_EQUAL_UINT8(2, s.alarmCount);
  for (int8_t pin : s.pins) TEST_ASSERT_EQUAL_INT8(PIN_DEFAULT, pin);
}

static void test_settings_pins_load_and_bad_ones_take_the_board_pin() {
  Settings saved = configDefaults();
  for (int8_t pin : saved.pins) TEST_ASSERT_EQUAL_INT8(PIN_DEFAULT, pin);
  const int8_t pins[PIN_ROLES] = { 23, 18, 64, -2, 0, PIN_DEFAULT, 34 };
  memcpy(saved.pins, pins, sizeof(pins));
  Settings s = loadCopy(saved);
  TEST_ASSERT_EQUAL_INT8(23, s.pins[ROLE_DIN]);
  TEST_ASSERT_EQUAL_INT8(18, s.pins[ROLE_CLK]);
  TEST_ASSERT_EQUAL_INT8(PIN_DEFAULT, s.pins[ROLE_CS]);   // 64 is past the last GPIO
  TEST_ASSERT_EQUAL_INT8(PIN_DEFAULT, s.pins[ROLE_GPS]);  // below PIN_DEFAULT
  TEST_ASSERT_EQUAL_INT8(0, s.pins[ROLE_BUTTON]);
  TEST_ASSERT_EQUAL_INT8(PIN_DEFAULT, s.pins[ROLE_BUZZER]);
  TEST_ASSERT_EQUAL_INT8(34, s.pins[ROLE_LDR]);
}

static void test_settings_version_4_has_home_assistant_off() {
  Settings v4 = savedLists();
  v4.powerSaving = 1;
  settingsStamp(&v4);
  const uint16_t V4_SIZE = 644;
  uint8_t bytes[1008];
  memset(bytes, 0x01, sizeof(bytes));  // what follows it is not read: 1 would turn Home Assistant on
  memcpy(bytes, &v4, V4_SIZE);
  bytes[2] = V4_SIZE & 0xFF;
  bytes[3] = V4_SIZE >> 8;
  Settings s;
  TEST_ASSERT_TRUE(settingsFromBytes(bytes, sizeof(bytes), configDefaults(), &s));
  TEST_ASSERT_EQUAL_UINT8(0, s.haOn);
  TEST_ASSERT_EQUAL_UINT16(HA_DEFAULT_PORT, s.haPort);
  TEST_ASSERT_EQUAL_STRING("", s.haHost);
  TEST_ASSERT_EQUAL_STRING("", s.haUser);
  TEST_ASSERT_EQUAL_STRING("", s.haPassword);
  TEST_ASSERT_EQUAL_UINT8(1, s.powerSaving);  // kept: Home Assistant is off
}

static void test_settings_home_assistant_loads_and_bad_values_are_fixed() {
  Settings saved = configDefaults();
  saved.haOn = 1;
  saved.haPort = 8883;
  strcpy(saved.haHost, "homeassistant.lan");
  strcpy(saved.haUser, "clock");
  strcpy(saved.haPassword, "pass word");
  saved.powerSaving = 1;  // cannot be on with Home Assistant
  Settings s = loadCopy(saved);
  TEST_ASSERT_EQUAL_UINT8(1, s.haOn);
  TEST_ASSERT_EQUAL_UINT16(8883, s.haPort);
  TEST_ASSERT_EQUAL_STRING("homeassistant.lan", s.haHost);
  TEST_ASSERT_EQUAL_STRING("clock", s.haUser);
  TEST_ASSERT_EQUAL_STRING("pass word", s.haPassword);
  TEST_ASSERT_EQUAL_UINT8(0, s.powerSaving);

  saved.haOn = 7;
  saved.haPort = 0;
  memset(saved.haHost, 'h', HA_HOST_SIZE);
  memset(saved.haUser, 'u', HA_LOGIN_SIZE);
  memset(saved.haPassword, 'p', HA_LOGIN_SIZE);
  s = loadCopy(saved);
  TEST_ASSERT_EQUAL_UINT8(0, s.haOn);
  TEST_ASSERT_EQUAL_UINT16(HA_DEFAULT_PORT, s.haPort);
  TEST_ASSERT_EQUAL_UINT32(HA_HOST_SIZE - 1, strlen(s.haHost));
  TEST_ASSERT_EQUAL_UINT32(HA_LOGIN_SIZE - 1, strlen(s.haUser));
  TEST_ASSERT_EQUAL_UINT32(HA_LOGIN_SIZE - 1, strlen(s.haPassword));

  saved.haOn = 1;
  saved.haHost[0] = '\0';  // on with no broker: off
  s = loadCopy(saved);
  TEST_ASSERT_EQUAL_UINT8(0, s.haOn);
}

static void test_settings_lists_load_and_bad_ones_take_the_defaults() {
  Settings s = loadCopy(savedLists());
  TEST_ASSERT_EQUAL_UINT8(2, s.alarmCount);
  TEST_ASSERT_EQUAL_HEX8(EVERY_DAY | ALARM_OFF, s.alarms[0].days);
  TEST_ASSERT_EQUAL_UINT8(2, s.reminderCount);
  TEST_ASSERT_EQUAL_STRING("RENT", s.reminders[1].text);

  // A bad alarm list takes the default list, and the reminder list stays
  Settings bad = savedLists();
  bad.alarmCount = 9;
  s = loadCopy(bad);
  TEST_ASSERT_EQUAL_UINT8(1, s.alarmCount);
  TEST_ASSERT_EQUAL_UINT8(2, s.reminderCount);
  bad = savedLists();
  bad.alarms[1].hour = 24;
  TEST_ASSERT_EQUAL_UINT8(1, loadCopy(bad).alarmCount);
  bad = savedLists();
  bad.alarms[1].days = ALARM_OFF;  // no day
  TEST_ASSERT_EQUAL_UINT8(1, loadCopy(bad).alarmCount);

  // A bad reminder list takes the default list, and the alarm list stays
  bad = savedLists();
  bad.reminderCount = 9;
  s = loadCopy(bad);
  assertDefaultLists(s, false);
  TEST_ASSERT_EQUAL_UINT8(2, s.alarmCount);
  bad = savedLists();
  bad.reminders[1].day = 32;
  assertDefaultLists(loadCopy(bad), false);
  bad = savedLists();
  memset(bad.reminders[0].text, 'X', REMINDER_TEXT_SIZE);  // no end mark
  assertDefaultLists(loadCopy(bad), false);

  // A place after the list gets an end mark too
  bad = savedLists();
  memset(bad.reminders[5].text, 'Y', REMINDER_TEXT_SIZE);
  s = loadCopy(bad);
  TEST_ASSERT_EQUAL_UINT8(2, s.reminderCount);
  TEST_ASSERT_EQUAL_UINT32(32, strlen(s.reminders[5].text));
}

int main() {
  UNITY_BEGIN();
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
  RUN_TEST(test_settings_layout_never_moves);
  RUN_TEST(test_settings_defaults_and_blank_storage);
  RUN_TEST(test_settings_version_1_loads);
  RUN_TEST(test_settings_shorter_older_copy_keeps_new_defaults);
  RUN_TEST(test_settings_newer_longer_copy_loads_known_fields);
  RUN_TEST(test_settings_bad_sizes_and_missing_end_marks);
  RUN_TEST(test_settings_values_out_of_range_take_the_defaults);
  RUN_TEST(test_settings_version_2_takes_the_default_lists);
  RUN_TEST(test_settings_lists_load_and_bad_ones_take_the_defaults);
  RUN_TEST(test_settings_version_3_keeps_the_board_pins);
  RUN_TEST(test_settings_pins_load_and_bad_ones_take_the_board_pin);
  RUN_TEST(test_settings_version_4_has_home_assistant_off);
  RUN_TEST(test_settings_home_assistant_loads_and_bad_values_are_fixed);
  RUN_TEST(test_keys_of_the_brightness_modes_and_reminder_repeats);
  RUN_TEST(test_valid_wifi_login);
  RUN_TEST(test_zone_without_daylight_saving);
  RUN_TEST(test_zones_with_daylight_saving);
  RUN_TEST(test_zone_west_of_utc_on_the_first_day_of_2000);
  RUN_TEST(test_zones_with_odd_offsets);
  return UNITY_END();
}
