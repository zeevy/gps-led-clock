// Unit tests for the web UI forms in lib/WifiLogic/WebForm and the POST size limit
// in include/core/web_limits.h. They run on the PC: pio test -e native

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "../../include/core/web_limits.h"
#include "ClockLogic.h"
#include "Events.h"
#include "Settings.h"
#include "WebForm.h"

void setUp() {}
void tearDown() {}

static Settings configDefaults() {
  Settings d;
  settingsDefaults(&d);
  strcpy(d.zoneRule, "IST-5:30");
  strcpy(d.welcomeText, "Arduino 32x8 GPS Clock");
  return d;
}

static const CpuSpeeds ESP32_SPEEDS = { 240, 240 };

static bool applyForm(const FormField* fields, uint8_t count, Settings* s, bool* h24, uint16_t* changed,
                      FlashText* error) {
  return applySettingsForm(fields, count, s, ESP32_SPEEDS, h24, changed, error);
}

static void test_settings_form_applies_every_field() {
  Settings s = configDefaults();
  bool h24 = false;
  uint16_t changed = 0;
  FlashText error = nullptr;
  FormField fields[] = {
    { "zone", "Australia/Sydney" }, { "rule", "AEST-10AEDT,M10.1.0,M4.1.0/3" }, { "h24", "1" },
    { "dayBri", "15" }, { "nightBri", "0" }, { "briMode", "ldr" }, { "nightFrom", "22" }, { "nightTo", "6" },
    { "chime", "1" }, { "infoEvery", "300" }, { "welcome", "Hi \xE2\x80\x93 there" }, { "saving", "1" },
    { "lat", "-33.8688" }, { "lon", "151.2093" }, { "cpu", "160" },
  };
  TEST_ASSERT_TRUE(applyForm(fields, 15, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("Australia/Sydney", s.zoneName);
  TEST_ASSERT_EQUAL_STRING("AEST-10AEDT,M10.1.0,M4.1.0/3", s.zoneRule);
  TEST_ASSERT_TRUE(h24);
  TEST_ASSERT_EQUAL_UINT8(15, s.dayBrightness);
  TEST_ASSERT_EQUAL_UINT8(0, s.nightBrightness);
  TEST_ASSERT_EQUAL_UINT8(2, s.brightnessMode);
  TEST_ASSERT_EQUAL_UINT8(22, s.nightStartHour);
  TEST_ASSERT_EQUAL_UINT8(6, s.nightEndHour);
  TEST_ASSERT_EQUAL_UINT8(1, s.hourlyChime);
  TEST_ASSERT_EQUAL_UINT16(300, s.infoEverySeconds);
  TEST_ASSERT_EQUAL_STRING("Hi - there", s.welcomeText);
  TEST_ASSERT_EQUAL_UINT8(1, s.powerSaving);
  TEST_ASSERT_EQUAL_UINT8(160, s.cpuMhz);
  TEST_ASSERT_EQUAL_FLOAT(-33.87f, s.latitude);  // kept to 2 decimals, about 1 km
  TEST_ASSERT_EQUAL_FLOAT(151.21f, s.longitude);
  TEST_ASSERT_EQUAL_HEX16(CHANGED_ZONE | CHANGED_FORMAT | CHANGED_BRIGHTNESS | CHANGED_CHIME | CHANGED_INFO |
                            CHANGED_WELCOME | CHANGED_POWER | CHANGED_POSITION | CHANGED_CPU,
                          changed);

  // The same values again change nothing
  TEST_ASSERT_TRUE(applyForm(fields, 14, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_HEX16(0, changed);

  // Only the night hours: the brightness and the chime use them
  FormField night[] = { { "nightTo", "7" } };
  TEST_ASSERT_TRUE(applyForm(night, 1, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_HEX16(CHANGED_BRIGHTNESS | CHANGED_CHIME, changed);

  // Empty latitude and longitude clear the position
  FormField clear[] = { { "lat", "" }, { "lon", "" } };
  TEST_ASSERT_TRUE(applyForm(clear, 2, &s, &h24, &changed, &error));
  TEST_ASSERT_TRUE(isnan(s.latitude));
  TEST_ASSERT_TRUE(isnan(s.longitude));
  TEST_ASSERT_EQUAL_HEX16(CHANGED_POSITION, changed);
}

static void assertRefused(const FormField* fields, uint8_t count, const char* why) {
  Settings s = configDefaults();
  Settings before = s;
  bool h24 = false;
  uint16_t changed = 0xBEEF;
  FlashText error = nullptr;
  TEST_ASSERT_FALSE_MESSAGE(applyForm(fields, count, &s, &h24, &changed, &error), why);
  TEST_ASSERT_NOT_NULL(error);
  TEST_ASSERT_EQUAL_MEMORY_MESSAGE(&before, &s, sizeof(Settings), why);  // nothing changed
  TEST_ASSERT_FALSE(h24);
  TEST_ASSERT_EQUAL_HEX16(0xBEEF, changed);
}

static void test_settings_form_refuses_bad_values_and_changes_nothing() {
  FormField a[] = { { "dayBri", "9" }, { "nightBri", "16" } };
  assertRefused(a, 2, "brightness over 15, after a good field");
  FormField b[] = { { "dayBri", "-1" } };
  assertRefused(b, 1, "a minus sign");
  FormField c[] = { { "dayBri", "" } };
  assertRefused(c, 1, "empty");
  FormField d[] = { { "briMode", "auto" } };
  assertRefused(d, 1, "unknown mode");
  FormField e[] = { { "nightFrom", "24" } };
  assertRefused(e, 1, "hour 24");
  FormField f[] = { { "infoEvery", "29" } };
  assertRefused(f, 1, "info under 30 s");
  FormField g[] = { { "infoEvery", "3601" } };
  assertRefused(g, 1, "info over an hour");
  FormField h[] = { { "chime", "yes" } };
  assertRefused(h, 1, "a switch that is not 1 or 0");
  FormField i[] = { { "welcome", "123456789012345678901234567890123" } };
  assertRefused(i, 1, "33 characters");
  FormField j[] = { { "zone", "Asia/Kolkata" } };
  assertRefused(j, 1, "a zone without its rule");
  FormField k[] = { { "zone", "Asia/Kol kata" }, { "rule", "IST-5:30" } };
  assertRefused(k, 2, "a space in the zone name");
  FormField l[] = { { "zone", "Asia/Kolkata" }, { "rule", "IST -5:30" } };
  assertRefused(l, 2, "a space in the rule");
  FormField m[] = { { "zone", "Asia/Kolkata" }, { "rule", "123456789012345678901234567890123456789012345678" } };
  assertRefused(m, 2, "a rule of 48 characters");
  FormField n[] = { { "lat", "12.5" } };
  assertRefused(n, 1, "a latitude without a longitude");
  FormField o[] = { { "lat", "91" }, { "lon", "10" } };
  assertRefused(o, 2, "latitude over 90");
  FormField p[] = { { "lat", "12.5x" }, { "lon", "10" } };
  assertRefused(p, 2, "not a number");
  FormField q[] = { { "lat", "0" }, { "lon", "0" } };
  assertRefused(q, 2, "0, 0 is no position");
  FormField r[] = { { "h24", "2" } };
  assertRefused(r, 1, "time format 2");
}

static void test_settings_form_with_unknown_fields_only_changes_nothing() {
  Settings s = configDefaults();
  bool h24 = true;
  uint16_t changed = 1;
  FlashText error = nullptr;
  FormField fields[] = { { "pass", "x" }, { "webPin", "123456" } };
  TEST_ASSERT_TRUE(applyForm(fields, 2, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_HEX16(0, changed);
  TEST_ASSERT_EQUAL_UINT32(NO_PIN, s.webPin);
}

static void test_wifi_form_keeps_or_replaces_the_password() {
  Settings saved = configDefaults();
  strcpy(saved.wifiName, "Home");
  strcpy(saved.wifiPassword, "secret123");
  char name[WIFI_NAME_SIZE];
  char pass[WIFI_PASSWORD_SIZE];
  FlashText error = nullptr;

  TEST_ASSERT_TRUE(wifiFormLogin("Home", nullptr, saved, name, pass, &error));  // the same network, no password typed
  TEST_ASSERT_EQUAL_STRING("Home", name);
  TEST_ASSERT_EQUAL_STRING("secret123", pass);

  TEST_ASSERT_TRUE(wifiFormLogin("Home", "newpass99", saved, name, pass, &error));
  TEST_ASSERT_EQUAL_STRING("newpass99", pass);

  TEST_ASSERT_TRUE(wifiFormLogin("Cafe", nullptr, saved, name, pass, &error));  // a new name with none: open
  TEST_ASSERT_EQUAL_STRING("Cafe", name);
  TEST_ASSERT_EQUAL_STRING("", pass);

  TEST_ASSERT_FALSE(wifiFormLogin("Cafe", "short", saved, name, pass, &error));
  TEST_ASSERT_EQUAL_STRING(WIFI_LOGIN_ERROR, flashAddress(error));  // the same text as the setup page
  TEST_ASSERT_FALSE(wifiFormLogin("", nullptr, saved, name, pass, &error));
  TEST_ASSERT_FALSE(wifiFormLogin(nullptr, nullptr, saved, name, pass, &error));
  TEST_ASSERT_FALSE(wifiFormLogin("123456789012345678901234567890123", "password1", saved, name, pass, &error));
}

static void test_phone_time() {
  uint32_t utc = 0;
  uint16_t ms = 0;
  FlashText error = nullptr;
  // 2025-12-07 10:00:00.250 UTC
  TEST_ASSERT_TRUE(parsePhoneTime("1765101600250", &utc, &ms, &error));
  TEST_ASSERT_EQUAL_UINT32(1765101600UL - 946684800UL, utc);
  TEST_ASSERT_EQUAL_UINT16(250, ms);
  TEST_ASSERT_EQUAL_UINT32(secondsSince2000(2025, 12, 7, 10, 0, 0), utc);

  TEST_ASSERT_TRUE(parsePhoneTime("1704067200000", &utc, &ms, &error));  // 2024-01-01, the first time taken
  TEST_ASSERT_FALSE(parsePhoneTime("1704067199999", &utc, &ms, &error));
  TEST_ASSERT_NOT_NULL(error);
  TEST_ASSERT_FALSE(parsePhoneTime("", &utc, &ms, &error));
  TEST_ASSERT_FALSE(parsePhoneTime(nullptr, &utc, &ms, &error));
  TEST_ASSERT_FALSE(parsePhoneTime("1765101600250.5", &utc, &ms, &error));
  TEST_ASSERT_FALSE(parsePhoneTime("-1765101600250", &utc, &ms, &error));
  TEST_ASSERT_FALSE(parsePhoneTime("9999999999999999", &utc, &ms, &error));  // 16 digits
  TEST_ASSERT_FALSE(parsePhoneTime("999999999999999", &utc, &ms, &error));   // after 2136
}

static void test_post_body_limit() {
  TEST_ASSERT_FALSE(webPostBodyTooLarge(0, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_FALSE(webPostBodyTooLarge(2048, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_TRUE(webPostBodyTooLarge(2049, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_TRUE(webPostBodyTooLarge(-1, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_TRUE(webPostBodyTooLarge(0x7FFFFFFFL, WEB_MAX_POST_BODY_BYTES));
}

// The S3 board's own pins (platformio.ini and the variant's SPI pins), in PinRole order
static const int8_t S3_PINS[PIN_ROLES] = { 11, 12, 10, 6, 4, 5, 1 };

static void test_pins_form_saves_only_what_moved() {
  FormField fields[] = { { "clk", "13" }, { "ldr", "2" }, { "din", "11" } };
  int8_t saved[PIN_ROLES] = { 0, 0, 0, 0, 0, 0, 0 };
  char error[80] = "";
  TEST_ASSERT_TRUE(applyPinsForm(fields, 3, CHIP_ESP32S3, S3_PINS, S3_PINS, saved, error, sizeof(error)));
  const int8_t want[PIN_ROLES] = { -1, 13, -1, -1, -1, -1, 2 };
  TEST_ASSERT_EQUAL_INT8_ARRAY(want, saved, PIN_ROLES);

  // Pins not sent stay as they run now, here the CLK moved before
  const int8_t inUse[PIN_ROLES] = { 11, 13, 10, 6, 4, 5, 1 };
  FormField back[] = { { "buzzer", "15" } };
  TEST_ASSERT_TRUE(applyPinsForm(back, 1, CHIP_ESP32S3, inUse, S3_PINS, saved, error, sizeof(error)));
  const int8_t want2[PIN_ROLES] = { -1, 13, -1, -1, -1, 15, -1 };
  TEST_ASSERT_EQUAL_INT8_ARRAY(want2, saved, PIN_ROLES);
}

static void test_pins_form_refuses_a_bad_set_and_says_which_job() {
  int8_t saved[PIN_ROLES] = { 7, 7, 7, 7, 7, 7, 7 };
  const int8_t untouched[PIN_ROLES] = { 7, 7, 7, 7, 7, 7, 7 };
  char error[80] = "";
  FormField word[] = { { "gps", "D2" } };
  TEST_ASSERT_FALSE(applyPinsForm(word, 1, CHIP_ESP32S3, S3_PINS, S3_PINS, saved, error, sizeof(error)));
  TEST_ASSERT_EQUAL_STRING("The GPS pin is a GPIO number.", error);
  FormField big[] = { { "gps", "64" } };
  TEST_ASSERT_FALSE(applyPinsForm(big, 1, CHIP_ESP32S3, S3_PINS, S3_PINS, saved, error, sizeof(error)));
  FormField minus[] = { { "gps", "-1" } };
  TEST_ASSERT_FALSE(applyPinsForm(minus, 1, CHIP_ESP32S3, S3_PINS, S3_PINS, saved, error, sizeof(error)));
  FormField adc2[] = { { "ldr", "11" } };
  TEST_ASSERT_FALSE(applyPinsForm(adc2, 1, CHIP_ESP32S3, S3_PINS, S3_PINS, saved, error, sizeof(error)));
  TEST_ASSERT_EQUAL_STRING("GPIO 11 cannot be the Light sensor pin on this board.", error);
  FormField twice[] = { { "buzzer", "6" } };
  TEST_ASSERT_FALSE(applyPinsForm(twice, 1, CHIP_ESP32S3, S3_PINS, S3_PINS, saved, error, sizeof(error)));
  TEST_ASSERT_EQUAL_STRING("The GPS and the Buzzer are both on GPIO 6.", error);
  TEST_ASSERT_EQUAL_INT8_ARRAY(untouched, saved, PIN_ROLES);  // a refused form saves nothing
}

static void test_alarms_form_reads_the_whole_list() {
  FormField fields[] = { { "n", "2" }, { "a1", "23,59,65,0" }, { "a0", "6,30,62,1" } };
  AlarmSetting alarms[SETTINGS_MAX_ALARMS];
  uint8_t count = 99;
  FlashText error = nullptr;
  TEST_ASSERT_TRUE(applyAlarmsForm(fields, 3, alarms, &count, &error));
  TEST_ASSERT_EQUAL_UINT8(2, count);
  TEST_ASSERT_EQUAL_UINT8(6, alarms[0].hour);
  TEST_ASSERT_EQUAL_UINT8(30, alarms[0].minute);
  TEST_ASSERT_EQUAL_HEX8(MONDAY_TO_FRIDAY, alarms[0].days);
  TEST_ASSERT_EQUAL_UINT8(23, alarms[1].hour);
  TEST_ASSERT_EQUAL_UINT8(59, alarms[1].minute);
  TEST_ASSERT_EQUAL_HEX8(WEEKEND | ALARM_OFF, alarms[1].days);  // on=0 switches it off

  FormField empty[] = { { "n", "0" } };
  TEST_ASSERT_TRUE(applyAlarmsForm(empty, 1, alarms, &count, &error));
  TEST_ASSERT_EQUAL_UINT8(0, count);
}

static void assertAlarmsRefused(const FormField* fields, uint8_t count, const char* expected) {
  AlarmSetting alarms[SETTINGS_MAX_ALARMS];
  memset(alarms, 0xEE, sizeof(alarms));
  uint8_t size = 99;
  FlashText error = nullptr;
  TEST_ASSERT_FALSE_MESSAGE(applyAlarmsForm(fields, count, alarms, &size, &error), expected);
  TEST_ASSERT_EQUAL_STRING(expected, flashAddress(error));
  TEST_ASSERT_EQUAL_UINT8(99, size);
  for (size_t i = 0; i < sizeof(alarms); i++) TEST_ASSERT_EQUAL_HEX8(0xEE, reinterpret_cast<uint8_t*>(alarms)[i]);
}

static void test_alarms_form_refuses_bad_lists_and_changes_nothing() {
  const char* shape = "Send each alarm as hour,minute,days,on.";
  FormField noSize[] = { { "a0", "6,30,62,1" } };
  assertAlarmsRefused(noSize, 1, "Send the list size as n.");
  FormField nine[] = { { "n", "9" } };
  assertAlarmsRefused(nine, 1, "Up to 8 alarms.");
  FormField missing[] = { { "n", "2" }, { "a0", "6,30,62,1" } };
  assertAlarmsRefused(missing, 2, shape);
  FormField three[] = { { "n", "1" }, { "a0", "6,30,62" } };
  assertAlarmsRefused(three, 2, shape);
  FormField five[] = { { "n", "1" }, { "a0", "6,30,62,1,1" } };
  assertAlarmsRefused(five, 2, shape);
  FormField onTwo[] = { { "n", "1" }, { "a0", "6,30,62,2" } };
  assertAlarmsRefused(onTwo, 2, shape);
  FormField hour24[] = { { "n", "1" }, { "a0", "24,0,62,1" } };
  assertAlarmsRefused(hour24, 2, "An alarm time is 00:00 to 23:59.");
  FormField minute60[] = { { "n", "1" }, { "a0", "6,60,62,1" } };
  assertAlarmsRefused(minute60, 2, "An alarm time is 00:00 to 23:59.");
  FormField noDay[] = { { "n", "1" }, { "a0", "6,30,0,1" } };
  assertAlarmsRefused(noDay, 2, "Pick at least one day for each alarm.");
  FormField offBit[] = { { "n", "1" }, { "a0", "6,30,128,1" } };
  assertAlarmsRefused(offBit, 2, "Pick at least one day for each alarm.");
  FormField secondBad[] = { { "n", "2" }, { "a0", "6,30,62,1" }, { "a1", "6,30,62,x" } };
  assertAlarmsRefused(secondBad, 3, shape);  // the good first one is not kept either
}

static void test_reminders_form_reads_each_kind() {
  FormField fields[] = {
    { "n", "4" },
    { "r0", "yearly,5,1999,25,12,9,0,10,CHRISTMAS" },
    { "r1", "monthly,5,1999,31,7,10,5,0,PAY RENT, GAS" },
    { "r2", "once,5,2027,15,3,16,30,0,DENTIST" },
    { "r3", "days,18,1999,4,7,18,0,0,\xE2\x80\x9CGYM\xE2\x80\x9D" },
  };
  Reminder reminders[SETTINGS_MAX_REMINDERS];
  uint8_t count = 99;
  FlashText error = nullptr;
  TEST_ASSERT_TRUE(applyRemindersForm(fields, 5, reminders, &count, &error));
  TEST_ASSERT_EQUAL_UINT8(4, count);
  // Each kind keeps only its own fields, the others are 0
  Reminder expected[] = {
    { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" },
    { MONTHLY, 0, 31, 0, 10, 5, 0, "PAY RENT, GAS" },  // the text keeps its comma
    { ONCE, 2027, 15, 3, 16, 30, 0, "DENTIST" },
    { MONDAY | THURSDAY, 0, 0, 0, 18, 0, 0, "\"GYM\"" },  // curly quotes made plain
  };
  for (uint8_t i = 0; i < 4; i++) {
    TEST_ASSERT_EQUAL_HEX8(expected[i].repeat, reminders[i].repeat);
    TEST_ASSERT_EQUAL_UINT16(expected[i].year, reminders[i].year);
    TEST_ASSERT_EQUAL_UINT8(expected[i].day, reminders[i].day);
    TEST_ASSERT_EQUAL_UINT8(expected[i].month, reminders[i].month);
    TEST_ASSERT_EQUAL_UINT8(expected[i].hour, reminders[i].hour);
    TEST_ASSERT_EQUAL_UINT8(expected[i].minute, reminders[i].minute);
    TEST_ASSERT_EQUAL_UINT8(expected[i].countdownDays, reminders[i].countdownDays);
    TEST_ASSERT_EQUAL_STRING(expected[i].text, reminders[i].text);
  }
}

static void assertRemindersRefused(const char* value, const char* expected) {
  FormField fields[] = { { "n", "1" }, { "r0", value } };
  Reminder reminders[SETTINGS_MAX_REMINDERS];
  memset(reminders, 0xEE, sizeof(reminders));
  uint8_t size = 99;
  FlashText error = nullptr;
  TEST_ASSERT_FALSE_MESSAGE(applyRemindersForm(fields, 2, reminders, &size, &error), value);
  TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, error, value);
  TEST_ASSERT_EQUAL_UINT8(99, size);
  for (size_t i = 0; i < sizeof(reminders); i++) {
    TEST_ASSERT_EQUAL_HEX8(0xEE, reinterpret_cast<uint8_t*>(reminders)[i]);
  }
}

static void test_reminders_form_refuses_bad_reminders_and_changes_nothing() {
  const char* shape = "Send each reminder as repeat,days,year,day,month,hour,minute,countdown,text.";
  const char* date = "That reminder date does not exist.";
  const char* text = "Each reminder needs a text of 1 to 32 characters.";
  assertRemindersRefused("yearly,0,0,25,12,9,0,10", shape);
  assertRemindersRefused("yearly,0,0,25,12,9,0,x,TEXT", shape);
  assertRemindersRefused("weekly,1,0,0,0,9,0,0,TEXT", "A reminder repeats once, days, monthly or yearly.");
  assertRemindersRefused("yearly,0,0,25,12,24,0,0,TEXT", "A reminder time is 00:00 to 23:59.");
  assertRemindersRefused("yearly,0,0,25,12,9,60,0,TEXT", "A reminder time is 00:00 to 23:59.");
  assertRemindersRefused("yearly,0,0,25,12,9,0,256,TEXT", "The countdown is 0 to 255 days.");
  assertRemindersRefused("days,0,0,0,0,9,0,0,TEXT", "Pick at least one day for each weekly reminder.");
  assertRemindersRefused("days,128,0,0,0,9,0,0,TEXT", "Pick at least one day for each weekly reminder.");
  assertRemindersRefused("yearly,0,0,25,12,9,0,0,", text);
  assertRemindersRefused("yearly,0,0,25,12,9,0,0,\xF0\x9F\x98\x80", text);  // only an emoji: nothing to show
  assertRemindersRefused("yearly,0,0,25,12,9,0,0,123456789012345678901234567890123", text);
  assertRemindersRefused("once,0,2027,29,2,9,0,0,TEXT", date);   // 2027 is not a leap year
  assertRemindersRefused("once,0,2023,1,1,9,0,0,TEXT", date);
  assertRemindersRefused("once,0,2136,1,1,9,0,0,TEXT", date);
  assertRemindersRefused("yearly,0,0,30,2,9,0,0,TEXT", date);
  assertRemindersRefused("yearly,0,0,31,4,9,0,0,TEXT", date);
  assertRemindersRefused("monthly,0,0,0,0,9,0,0,TEXT", date);
  assertRemindersRefused("monthly,0,0,32,0,9,0,0,TEXT", date);

  FormField nine[] = { { "n", "9" } };
  Reminder reminders[SETTINGS_MAX_REMINDERS];
  uint8_t size = 0;
  FlashText error = nullptr;
  TEST_ASSERT_FALSE(applyRemindersForm(nine, 1, reminders, &size, &error));
  TEST_ASSERT_EQUAL_STRING("Up to 8 reminders.", flashAddress(error));
}

static void test_message_form() {
  char text[REMINDER_TEXT_SIZE];
  uint8_t minutes = 99;
  FlashText error = nullptr;
  TEST_ASSERT_TRUE(messageForm("Tea is ready", "", text, &minutes, &error));
  TEST_ASSERT_EQUAL_STRING("Tea is ready", text);
  TEST_ASSERT_EQUAL_UINT8(0, minutes);
  TEST_ASSERT_TRUE(messageForm("TEA", nullptr, text, &minutes, &error));
  TEST_ASSERT_EQUAL_UINT8(0, minutes);
  TEST_ASSERT_TRUE(messageForm("TEA", "60", text, &minutes, &error));
  TEST_ASSERT_EQUAL_UINT8(60, minutes);
  TEST_ASSERT_TRUE(messageForm("\xE2\x80\x9CTEA\xE2\x80\x9D", "1", text, &minutes, &error));
  TEST_ASSERT_EQUAL_STRING("\"TEA\"", text);

  const char* bad[][2] = {
    { "TEA", "61" }, { "TEA", "-1" }, { "TEA", "5m" },
  };
  for (auto& form : bad) {
    error = nullptr;
    TEST_ASSERT_FALSE_MESSAGE(messageForm(form[0], form[1], text, &minutes, &error), form[1]);
    TEST_ASSERT_EQUAL_STRING("Repeat it for 0 to 60 minutes.", flashAddress(error));
  }
  const char* badText[] = { nullptr, "", "\xF0\x9F\x98\x80", "123456789012345678901234567890123" };
  for (const char* t : badText) {
    error = nullptr;
    TEST_ASSERT_FALSE(messageForm(t, "1", text, &minutes, &error));
    TEST_ASSERT_EQUAL_STRING("Type a message of 1 to 32 characters.", flashAddress(error));
  }
}

static void test_ha_form_saves_only_what_was_sent() {
  Settings s = configDefaults();
  strcpy(s.haHost, "homeassistant.lan");
  strcpy(s.haPassword, "old");
  s.powerSaving = 1;
  FormField fields[] = { { "on", "1" }, { "host", "homeassistant.lan" }, { "port", "8883" }, { "user", "clock" } };
  uint16_t changed = 0;
  FlashText error = nullptr;
  TEST_ASSERT_TRUE(applyHaForm(fields, 4, &s, &changed, &error));
  TEST_ASSERT_EQUAL_HEX16(CHANGED_HA | CHANGED_POWER, changed);
  TEST_ASSERT_EQUAL_UINT8(1, s.haOn);
  TEST_ASSERT_EQUAL_STRING("homeassistant.lan", s.haHost);
  TEST_ASSERT_EQUAL_UINT16(8883, s.haPort);
  TEST_ASSERT_EQUAL_STRING("clock", s.haUser);
  TEST_ASSERT_EQUAL_STRING("old", s.haPassword);  // not sent: kept
  TEST_ASSERT_EQUAL_UINT8(0, s.powerSaving);      // Home Assistant on turns power saving off

  // The same values again change nothing
  TEST_ASSERT_TRUE(applyHaForm(fields, 4, &s, &changed, &error));
  TEST_ASSERT_EQUAL_HEX16(0, changed);

  // An empty password means none
  FormField none[] = { { "password", "" } };
  TEST_ASSERT_TRUE(applyHaForm(none, 1, &s, &changed, &error));
  TEST_ASSERT_EQUAL_HEX16(CHANGED_HA, changed);
  TEST_ASSERT_EQUAL_STRING("", s.haPassword);

  // Off keeps the broker for next time
  FormField off[] = { { "on", "0" } };
  TEST_ASSERT_TRUE(applyHaForm(off, 1, &s, &changed, &error));
  TEST_ASSERT_EQUAL_UINT8(0, s.haOn);
  TEST_ASSERT_EQUAL_STRING("homeassistant.lan", s.haHost);
}

static void test_ha_form_refuses_bad_values() {
  struct Case {
    const char* name;
    const char* value;
  };
  char longHost[80];
  memset(longHost, 'h', sizeof(longHost) - 1);
  longHost[HA_HOST_SIZE - 1] = '\0';  // 63: the most
  char tooLong[80];
  memset(tooLong, 'h', sizeof(tooLong) - 1);
  tooLong[HA_HOST_SIZE] = '\0';  // 64
  const Case bad[] = {
    { "host", "" }, { "host", "my broker" }, { "host", "-broker" }, { "host", ".lan" }, { "host", "broker:1883" },
    { "host", tooLong }, { "port", "0" }, { "port", "65536" }, { "port", "18 83" }, { "port", "" },
    { "user", "caf\xC3\xA9" }, { "user", "tab\there" }, { "password", tooLong }, { "on", "yes" },
  };
  for (const Case& c : bad) {
    Settings s = configDefaults();
    strcpy(s.haHost, "broker.lan");
    Settings before = s;
    FormField field[] = { { c.name, c.value } };
    uint16_t changed = 0xFFFF;
    FlashText error = nullptr;
    TEST_ASSERT_FALSE_MESSAGE(applyHaForm(field, 1, &s, &changed, &error), c.value);
    TEST_ASSERT_NOT_NULL(error);
    TEST_ASSERT_EQUAL_MEMORY(&before, &s, sizeof(Settings));
  }

  Settings s = configDefaults();
  FormField onWithoutBroker[] = { { "on", "1" } };
  uint16_t changed = 0;
  FlashText error = nullptr;
  TEST_ASSERT_FALSE(applyHaForm(onWithoutBroker, 1, &s, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("Set the broker first.", flashAddress(error));

  FormField good[] = { { "host", longHost }, { "user", "a b!~" }, { "password", "p@ss w0rd" } };
  TEST_ASSERT_TRUE(applyHaForm(good, 3, &s, &changed, &error));
  FormField ip[] = { { "host", "192.168.1.20" }, { "on", "1" }, { "password", "p@ss w0rd" } };
  TEST_ASSERT_TRUE(applyHaForm(ip, 3, &s, &changed, &error));
}

static void test_new_broker_needs_the_password_again() {
  Settings s = configDefaults();
  strcpy(s.haHost, "homeassistant.lan");
  strcpy(s.haPassword, "secret");
  uint16_t changed = 0;
  FlashText error = nullptr;

  FormField moved[] = { { "host", "evil.lan" } };
  Settings before = s;
  TEST_ASSERT_FALSE(applyHaForm(moved, 1, &s, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("Type the password again for the new broker, or tick No password.", flashAddress(error));
  TEST_ASSERT_EQUAL_MEMORY(&before, &s, sizeof(Settings));

  FormField sameHost[] = { { "host", "homeassistant.lan" }, { "port", "1884" } };
  TEST_ASSERT_TRUE(applyHaForm(sameHost, 2, &s, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("secret", s.haPassword);  // the same broker keeps it

  FormField typed[] = { { "host", "mqtt.lan" }, { "password", "new" } };
  TEST_ASSERT_TRUE(applyHaForm(typed, 2, &s, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("new", s.haPassword);

  FormField cleared[] = { { "host", "other.lan" }, { "password", "" } };
  TEST_ASSERT_TRUE(applyHaForm(cleared, 2, &s, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("", s.haPassword);

  FormField noneSaved[] = { { "host", "third.lan" } };  // nothing to carry off
  TEST_ASSERT_TRUE(applyHaForm(noneSaved, 1, &s, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("third.lan", s.haHost);
}

static void test_list_version_must_match_when_sent() {
  FormField none[] = { { "n", "0" } };
  TEST_ASSERT_TRUE(formVersionMatches(none, 1, 7));  // a tool that sends no v
  FormField same[] = { { "v", "4294967295" }, { "n", "0" } };
  TEST_ASSERT_TRUE(formVersionMatches(same, 2, 4294967295UL));
  FormField older[] = { { "n", "0" }, { "v", "6" } };
  TEST_ASSERT_FALSE(formVersionMatches(older, 2, 7));
  FormField bad[] = { { "v", "" } };
  TEST_ASSERT_FALSE(formVersionMatches(bad, 1, 0));
  FormField big[] = { { "v", "4294967296" } };
  TEST_ASSERT_FALSE(formVersionMatches(big, 1, 0));
  FormField word[] = { { "v", "7x" } };
  TEST_ASSERT_FALSE(formVersionMatches(word, 1, 7));
}

static void test_power_saving_stays_off_with_home_assistant() {
  Settings s = configDefaults();
  s.haOn = 1;
  strcpy(s.haHost, "broker.lan");
  bool h24 = true;
  FormField fields[] = { { "saving", "1" } };
  uint16_t changed = 0;
  FlashText error = nullptr;
  TEST_ASSERT_FALSE(applySettingsForm(fields, 1, &s, ESP32_SPEEDS, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("Power saving stays off while Home Assistant is on.", flashAddress(error));
  TEST_ASSERT_EQUAL_UINT8(0, s.powerSaving);

  FormField offAgain[] = { { "saving", "0" } };  // off is always fine
  TEST_ASSERT_TRUE(applySettingsForm(offAgain, 1, &s, ESP32_SPEEDS, &h24, &changed, &error));
}

static void test_cpu_speed_from_the_list_only() {
  Settings s = configDefaults();
  bool h24 = true;
  uint16_t changed = 0;
  FlashText error = nullptr;
  FormField slower[] = { { "cpu", "160" } };
  TEST_ASSERT_TRUE(applyForm(slower, 1, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_UINT8(160, s.cpuMhz);
  TEST_ASSERT_EQUAL_HEX16(CHANGED_CPU, changed);

  FormField own[] = { { "cpu", "240" } };  // the board's own speed is kept as 0
  TEST_ASSERT_TRUE(applyForm(own, 1, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_UINT8(0, s.cpuMhz);
  TEST_ASSERT_EQUAL_HEX16(CHANGED_CPU, changed);

  TEST_ASSERT_TRUE(applyForm(own, 1, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_HEX16(0, changed);  // the same speed again changes nothing

  const char* wrong[] = { "120", "300", "336", "", "fast", "-80", "4294967376" };  // 336 would be 80 cut to a byte
  for (const char* value : wrong) {
    FormField field[] = { { "cpu", value } };
    TEST_ASSERT_FALSE_MESSAGE(applyForm(field, 1, &s, &h24, &changed, &error), value);
    TEST_ASSERT_EQUAL_STRING("Pick a CPU speed from the list.", flashAddress(error));
  }
  TEST_ASSERT_EQUAL_UINT8(0, s.cpuMhz);

  FormField top[] = { { "cpu", "240" } };
  TEST_ASSERT_FALSE(applySettingsForm(top, 1, &s, CpuSpeeds{ 160, 160 }, &h24, &changed, &error));  // an ESP32-C3
  FormField c3own[] = { { "cpu", "160" } };
  TEST_ASSERT_TRUE(applySettingsForm(c3own, 1, &s, CpuSpeeds{ 160, 160 }, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_UINT8(0, s.cpuMhz);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_settings_form_applies_every_field);
  RUN_TEST(test_settings_form_refuses_bad_values_and_changes_nothing);
  RUN_TEST(test_settings_form_with_unknown_fields_only_changes_nothing);
  RUN_TEST(test_wifi_form_keeps_or_replaces_the_password);
  RUN_TEST(test_phone_time);
  RUN_TEST(test_post_body_limit);
  RUN_TEST(test_pins_form_saves_only_what_moved);
  RUN_TEST(test_pins_form_refuses_a_bad_set_and_says_which_job);
  RUN_TEST(test_alarms_form_reads_the_whole_list);
  RUN_TEST(test_alarms_form_refuses_bad_lists_and_changes_nothing);
  RUN_TEST(test_reminders_form_reads_each_kind);
  RUN_TEST(test_reminders_form_refuses_bad_reminders_and_changes_nothing);
  RUN_TEST(test_message_form);
  RUN_TEST(test_ha_form_saves_only_what_was_sent);
  RUN_TEST(test_ha_form_refuses_bad_values);
  RUN_TEST(test_new_broker_needs_the_password_again);
  RUN_TEST(test_list_version_must_match_when_sent);
  RUN_TEST(test_power_saving_stays_off_with_home_assistant);
  RUN_TEST(test_cpu_speed_from_the_list_only);
  return UNITY_END();
}
