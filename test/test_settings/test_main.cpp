// Unit tests for the saved settings in lib/WifiLogic/Settings: the layout, older
// and newer copies, and values out of range. They run on the PC: pio test -e native

#include <math.h>
#include <stddef.h>
#include <string.h>
#include <unity.h>

#include "Events.h"
#include "PinRules.h"
#include "Reminders.h"
#include "Settings.h"

void setUp() {}
void tearDown() {}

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
  TEST_ASSERT_EQUAL_UINT8(0, s.cpuMhz);  // the board's own speed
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
  TEST_ASSERT_EQUAL_UINT32(235, offsetof(Settings, cpuMhz));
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
  bad.cpuMhz = 100;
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
  TEST_ASSERT_EQUAL_UINT8(0, s.cpuMhz);  // the board's own speed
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

static void assertAlarm(const AlarmSetting& expected, const AlarmSetting& actual) {
  TEST_ASSERT_EQUAL_UINT8(expected.hour, actual.hour);
  TEST_ASSERT_EQUAL_UINT8(expected.minute, actual.minute);
  TEST_ASSERT_EQUAL_UINT8(expected.days, actual.days);
}

static void test_new_alarm_list_keeps_live_and_saved_states_apart() {
  const AlarmSetting a = { 6, 30, MONDAY_TO_FRIDAY }, b = { 7, 0, EVERY_DAY }, c = { 8, 0, WEEKEND };
  const AlarmSetting d = { 9, 0, EVERY_DAY }, changedA = { 6, 31, MONDAY_TO_FRIDAY };
  Settings s = configDefaults();
  s.alarmCount = 3;
  s.alarms[0] = a;
  s.alarms[1] = b;
  s.alarms[2] = c;
  s.alarmDoneDays[0] = 4000;
  s.alarmDoneDays[1] = 4001;
  s.alarmDoneDays[5] = 4002;  // an old value past the list: the tail must be cleared
  AlarmState live[SETTINGS_MAX_ALARMS];
  live[0].doneDay = 5000;  // stopped under a test time: live only
  live[1].mode = ALARM_RINGING;
  live[1].sinceMs = 1234;
  live[6].doneDay = 4003;
  s.alarms[5] = { 9, 9, EVERY_DAY };

  const AlarmSetting next[] = { c, a, d, changedA };
  settingsSetAlarms(&s, live, next, 4);
  TEST_ASSERT_EQUAL_UINT8(4, s.alarmCount);
  for (uint8_t i = 0; i < 4; i++) assertAlarm(next[i], s.alarms[i]);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, live[0].doneDay);  // c had no stop
  TEST_ASSERT_EQUAL_UINT16(5000, live[1].doneDay);    // a keeps its live day
  TEST_ASSERT_EQUAL_UINT16(4000, s.alarmDoneDays[1]);  // and its saved day
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.alarmDoneDays[0]);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, live[2].doneDay);  // d is new
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, live[3].doneDay);  // a changed alarm starts fresh
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.alarmDoneDays[3]);
  for (uint8_t i = 0; i < 4; i++) TEST_ASSERT_EQUAL_UINT8(ALARM_IDLE, live[i].mode);  // b rang and is gone
  for (uint8_t i = 4; i < SETTINGS_MAX_ALARMS; i++) {
    assertAlarm(AlarmSetting(), s.alarms[i]);
    TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.alarmDoneDays[i]);
    TEST_ASSERT_EQUAL_UINT16(NO_DAY, live[i].doneDay);
  }
}

static void test_alarm_that_stays_keeps_its_state() {
  Settings s = configDefaults();  // one alarm, 06:30 Monday to Friday
  AlarmState live[SETTINGS_MAX_ALARMS];
  live[0].mode = ALARM_SNOOZED;
  live[0].sinceMs = 777;
  const AlarmSetting next[] = { { 5, 0, EVERY_DAY }, s.alarms[0] };
  settingsSetAlarms(&s, live, next, 2);
  TEST_ASSERT_EQUAL_UINT8(ALARM_IDLE, live[0].mode);
  TEST_ASSERT_EQUAL_UINT8(ALARM_SNOOZED, live[1].mode);
  TEST_ASSERT_EQUAL_UINT32(777, live[1].sinceMs);

  settingsSetAlarms(&s, live, nullptr, 0);  // the list emptied
  TEST_ASSERT_EQUAL_UINT8(0, s.alarmCount);
  TEST_ASSERT_EQUAL_UINT8(ALARM_IDLE, live[1].mode);
  assertAlarm(AlarmSetting(), s.alarms[0]);
}

static void test_switched_off_alarm_gets_no_days_for_the_event_code() {
  Settings s = configDefaults();
  s.alarms[1] = { 7, 0, EVERY_DAY | ALARM_OFF };
  s.alarms[2] = { 8, 0, WEEKEND };
  AlarmSetting active[SETTINGS_MAX_ALARMS];
  settingsActiveAlarms(s, active);
  assertAlarm(s.alarms[0], active[0]);
  assertAlarm({ 7, 0, 0 }, active[1]);
  assertAlarm(s.alarms[2], active[2]);
  TEST_ASSERT_EQUAL_UINT8(EVERY_DAY | ALARM_OFF, s.alarms[1].days);  // the settings keep the days
}

static void test_new_reminder_list_keeps_live_and_saved_days_apart() {
  Settings s = configDefaults();  // one reminder, CHRISTMAS
  const Reminder rent = { MONTHLY, 0, 31, 0, 8, 0, 0, "RENT" };
  s.reminderCount = 2;
  s.reminders[1] = rent;
  s.reminderClearedDays[0] = 4000;
  s.reminderClearedDays[1] = 4001;
  uint16_t live[SETTINGS_MAX_REMINDERS];
  for (uint16_t& day : live) day = NO_DAY;
  live[0] = 5000;  // cleared under a test time: live only
  live[1] = 4001;
  live[2] = 4002;  // old values past the new list: the tail must be cleared
  s.reminderClearedDays[2] = 4002;
  strcpy(s.reminders[2].text, "OLD");

  Reminder renamed = rent;
  strcpy(renamed.text, "RENT DUE");  // an edited text counts as a new reminder
  const Reminder next[] = { renamed, s.reminders[0] };
  settingsSetReminders(&s, live, next, 2);
  TEST_ASSERT_EQUAL_UINT8(2, s.reminderCount);
  TEST_ASSERT_EQUAL_STRING("RENT DUE", s.reminders[0].text);
  TEST_ASSERT_EQUAL_STRING("CHRISTMAS", s.reminders[1].text);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, live[0]);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.reminderClearedDays[0]);
  TEST_ASSERT_EQUAL_UINT16(5000, live[1]);
  TEST_ASSERT_EQUAL_UINT16(4000, s.reminderClearedDays[1]);
  for (uint8_t i = 2; i < SETTINGS_MAX_REMINDERS; i++) {
    TEST_ASSERT_EQUAL_STRING("", s.reminders[i].text);
    TEST_ASSERT_EQUAL_UINT16(NO_DAY, live[i]);
    TEST_ASSERT_EQUAL_UINT16(NO_DAY, s.reminderClearedDays[i]);
  }
}

static void test_position_kept_to_2_decimals() {
  TEST_ASSERT_EQUAL_FLOAT(17.39f, roundedPosition(17.3851f));
  TEST_ASSERT_EQUAL_FLOAT(17.38f, roundedPosition(17.3849f));
  TEST_ASSERT_EQUAL_FLOAT(-33.87f, roundedPosition(-33.8688f));  // south and west round the same way
  TEST_ASSERT_EQUAL_FLOAT(-0.01f, roundedPosition(-0.006f));
  TEST_ASSERT_EQUAL_FLOAT(180.0f, roundedPosition(179.999f));
  TEST_ASSERT_EQUAL_FLOAT(78.49f, roundedPosition(78.49f));       // 2 decimals stay as they are
  TEST_ASSERT_TRUE(isnan(roundedPosition(NAN)));                   // no position stays none
}

static void test_cpu_speed_rules() {
  const CpuSpeeds s3 = { 240, 240 };
  const CpuSpeeds c3 = { 160, 160 };
  const CpuSpeeds d1 = { 80, 80 };
  TEST_ASSERT_TRUE(cpuSpeedAllowed(s3, 0));
  TEST_ASSERT_TRUE(cpuSpeedAllowed(s3, 80));
  TEST_ASSERT_TRUE(cpuSpeedAllowed(s3, 160));
  TEST_ASSERT_TRUE(cpuSpeedAllowed(s3, 240));
  TEST_ASSERT_FALSE(cpuSpeedAllowed(s3, 120));
  TEST_ASSERT_FALSE(cpuSpeedAllowed(c3, 240));  // the C3 and C6 stop at 160
  TEST_ASSERT_TRUE(cpuSpeedAllowed(c3, 160));
  TEST_ASSERT_FALSE(cpuSpeedAllowed(d1, 160));
  TEST_ASSERT_TRUE(cpuSpeedAllowed(d1, 80));

  TEST_ASSERT_EQUAL_UINT8(240, cpuSpeedToRun(s3, 0, false));   // nothing saved: the board's own
  TEST_ASSERT_EQUAL_UINT8(160, cpuSpeedToRun(s3, 160, false));
  TEST_ASSERT_EQUAL_UINT8(80, cpuSpeedToRun(s3, 240, true));   // power saving wins
  TEST_ASSERT_EQUAL_UINT8(80, cpuSpeedToRun(s3, 0, true));
  TEST_ASSERT_EQUAL_UINT8(160, cpuSpeedToRun(c3, 240, false));  // a save from a faster board
  TEST_ASSERT_EQUAL_UINT8(80, cpuSpeedToRun(d1, 0, false));
}

int main() {
  UNITY_BEGIN();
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
  RUN_TEST(test_new_alarm_list_keeps_live_and_saved_states_apart);
  RUN_TEST(test_alarm_that_stays_keeps_its_state);
  RUN_TEST(test_switched_off_alarm_gets_no_days_for_the_event_code);
  RUN_TEST(test_new_reminder_list_keeps_live_and_saved_days_apart);
  RUN_TEST(test_position_kept_to_2_decimals);
  RUN_TEST(test_cpu_speed_rules);
  return UNITY_END();
}
