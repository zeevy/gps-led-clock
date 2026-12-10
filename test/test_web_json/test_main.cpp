// Unit tests for the web UI JSON replies in lib/WifiLogic/WebJson. They run on the PC: pio test -e native

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "ClockLogic.h"
#include "Events.h"
#include "Settings.h"
#include "WebJson.h"
#include "WifiJoin.h"

void setUp() {}
void tearDown() {}

static Settings configDefaults() {
  Settings d;
  settingsDefaults(&d);
  strcpy(d.zoneRule, "IST-5:30");
  strcpy(d.welcomeText, "Arduino 32x8 GPS Clock");
  return d;
}

// ---------------------------------------------------------------------------
// The replies
// ---------------------------------------------------------------------------

static StateView sampleState() {
  StateView v = {};
  v.version = "2.1.0";
  v.board = "esp32dev";
  v.upSeconds = 86400;
  v.freeHeap = 182340;
  v.live = true;
  v.utc1970 = 1765101600;
  v.offsetSeconds = 19800;
  v.source = TIME_FROM_GPS;
  v.agoSeconds = 3;
  v.is24Hour = true;
  v.gpsData = true;
  v.satsSeen = 11;
  v.satsUsed = 4;
  v.gpsFix = true;
  v.hasAlarm = true;
  v.alarmHour = 6;
  v.alarmMinute = 30;
  v.alarmDays = 1;
  v.ring = RING_IDLE;
  v.wifi = F("online");
  v.rssi = -61;
  v.ip = "192.168.1.23";
  v.host = "gps-clock-1a2b";
  v.brightness = 10;
  v.frame[0] = 0x80;
  v.frame[31] = 0x01;
  return v;
}

static void test_state_json() {
  char buffer[700];
  JsonOut out(buffer, sizeof(buffer));
  writeStateJson(out, sampleState());
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"ver\":\"2.1.0\",\"board\":\"esp32dev\",\"up\":86400,\"heap\":182340,\"live\":true,"
    "\"utc\":1765101600,\"off\":19800,\"src\":\"gps\",\"ago\":3,\"h24\":true,"
    "\"gps\":{\"data\":true,\"seen\":11,\"used\":4,\"fix\":true},"
    "\"alarm\":{\"h\":6,\"m\":30,\"days\":1},\"ring\":\"idle\",\"msg\":null,\"wifi\":\"online\",\"rssi\":-61,"
    "\"ip\":\"192.168.1.23\",\"host\":\"gps-clock-1a2b\",\"bri\":10,"
    "\"frame\":\"8000000000000000000000000000000000000000000000000000000000000001\"}",
    buffer);
}

static void test_state_json_without_time_or_alarm() {
  StateView v = sampleState();
  v.utc1970 = 0;
  v.source = TIME_FROM_NONE;
  v.agoSeconds = -1;
  v.hasAlarm = false;
  v.ring = RING_SNOOZED;
  char buffer[700];
  JsonOut out(buffer, sizeof(buffer));
  writeStateJson(out, v);
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"utc\":0,"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"src\":\"none\",\"ago\":-1,"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"alarm\":null,\"ring\":\"snoozed\","));
}

static void test_settings_json_never_has_the_password_or_pin() {
  Settings s = configDefaults();
  strcpy(s.zoneName, "Asia/Kolkata");
  strcpy(s.wifiName, "Home");
  strcpy(s.wifiPassword, "secret123");
  s.webPin = 482913;
  s.latitude = 17.385f;
  s.longitude = 78.4867f;
  char buffer[400];
  JsonOut out(buffer, sizeof(buffer));
  writeSettingsJson(out, s, true, CpuSpeeds{ 240, 240 });
  TEST_ASSERT_EQUAL_STRING(
    "{\"zone\":\"Asia/Kolkata\",\"rule\":\"IST-5:30\",\"h24\":true,\"dayBri\":10,\"nightBri\":5,"
    "\"briMode\":\"sun\",\"nightFrom\":21,\"nightTo\":7,\"chime\":false,\"infoEvery\":150,"
    "\"welcome\":\"Arduino 32x8 GPS Clock\",\"saving\":false,\"cpu\":0,\"cpuOwn\":240,\"cpuTop\":240,\"ha\":false,"
    "\"lat\":17.39,\"lon\":78.49}",  // a value saved with more decimals goes out with 2
    buffer);
  TEST_ASSERT_NULL(strstr(buffer, "secret123"));
  TEST_ASSERT_NULL(strstr(buffer, "482913"));

  s.latitude = NAN;
  s.longitude = NAN;
  JsonOut again(buffer, sizeof(buffer));
  writeSettingsJson(again, s, false, CpuSpeeds{ 240, 240 });
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"lat\":null,\"lon\":null}"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"h24\":false,"));
}

struct FakeScan {
  const char* names[6];
  int rssi[6];
  bool lock[6];
};

struct NetsContext {
  FakeScan* scan;
  uint8_t* order;
};

static bool netAt(void* context, uint8_t place, WifiNetView* net) {
  NetsContext* nets = static_cast<NetsContext*>(context);
  uint8_t i = nets->order[place];
  net->ssid = nets->scan->names[i];
  net->rssi = nets->scan->rssi[i];
  net->lock = nets->scan->lock[i];
  return true;
}

static void test_wifi_json() {
  FakeScan scan = { { "Home", "Cafe \"2\"", "", "", "", "" }, { -58, -80 }, { true, false } };
  uint8_t order[] = { 0, 1 };
  NetsContext nets = { &scan, order };
  WifiView view = { "Home", F("online"), "192.168.1.23", "gps-clock-1a2b", -61, SCAN_DONE, 2, netAt, &nets };
  char buffer[2048];  // as the clock's reply
  JsonOut out(buffer, sizeof(buffer));
  writeWifiJson(out, view);
  TEST_ASSERT_EQUAL_STRING(
    "{\"ssid\":\"Home\",\"state\":\"online\",\"ip\":\"192.168.1.23\",\"host\":\"gps-clock-1a2b\","
    "\"rssi\":-61,\"scan\":\"done\",\"nets\":[{\"ssid\":\"Home\",\"rssi\":-58,\"lock\":true},"
    "{\"ssid\":\"Cafe \\\"2\\\"\",\"rssi\":-80,\"lock\":false}]}",
    buffer);
}

static bool oddNetAt(void* context, uint8_t place, WifiNetView* net) {
  net->ssid = static_cast<const char*>(context);
  net->rssi = -128;
  net->lock = false;
  return place < WIFI_NETS_MAX;
}

static void test_wifi_json_lists_only_the_networks_that_fit() {
  char name[33];
  memset(name, 0x01, 32);  // each one is written as \u0001, 6 bytes
  name[32] = '\0';
  WifiView view = { "Home", F("online"), "192.168.1.23", "gps-clock-1a2b", -61, SCAN_DONE, WIFI_NETS_MAX, oddNetAt, name };
  static char buffer[2048];
  JsonOut out(buffer, sizeof(buffer));
  writeWifiJson(out, view);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING("]}", buffer + out.length() - 2);
  int listed = 0;
  for (const char* p = buffer; (p = strstr(p, "\"lock\"")) != nullptr; p++) listed++;
  TEST_ASSERT_TRUE(listed >= 8 && listed < WIFI_NETS_MAX);
}

// ---------------------------------------------------------------------------
// Alarms, reminders and the message
// ---------------------------------------------------------------------------

static void test_state_json_with_a_message() {
  StateView v = sampleState();
  v.message = "TEA \"NOW\"";
  v.messageLeft = 240;
  char buffer[700];
  JsonOut out(buffer, sizeof(buffer));
  writeStateJson(out, v);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"ring\":\"idle\",\"msg\":{\"text\":\"TEA \\\"NOW\\\"\",\"left\":240},\"wifi\":"));
}

static void test_alarms_json() {
  AlarmSetting alarms[] = { { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND | ALARM_OFF } };
  char buffer[200];
  JsonOut out(buffer, sizeof(buffer));
  writeAlarmsJson(out, alarms, 2, 4294967295UL);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"version\":4294967295,\"max\":8,\"alarms\":[{\"h\":6,\"m\":30,\"days\":62,\"on\":true},{\"h\":8,\"m\":0,\"days\":65,\"on\":false}]}",
    buffer);

  JsonOut none(buffer, sizeof(buffer));
  writeAlarmsJson(none, alarms, 0, 0);
  TEST_ASSERT_EQUAL_STRING("{\"version\":0,\"max\":8,\"alarms\":[]}", buffer);
}

static void test_reminders_json() {
  Reminder reminders[] = {
    { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" },
    { MONTHLY, 0, 31, 0, 10, 5, 0, "RENT \"NOW\"" },
    { ONCE, 2027, 15, 3, 16, 30, 0, "DENTIST" },
    { MONDAY | THURSDAY, 0, 0, 0, 18, 0, 0, "GYM" },
  };
  char buffer[700];
  JsonOut out(buffer, sizeof(buffer));
  writeRemindersJson(out, reminders, 4, 12);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"version\":12,\"max\":8,\"reminders\":["
    "{\"repeat\":\"yearly\",\"days\":0,\"year\":0,\"day\":25,\"month\":12,\"h\":9,\"m\":0,\"countdown\":10,"
    "\"text\":\"CHRISTMAS\"},"
    "{\"repeat\":\"monthly\",\"days\":0,\"year\":0,\"day\":31,\"month\":0,\"h\":10,\"m\":5,\"countdown\":0,"
    "\"text\":\"RENT \\\"NOW\\\"\"},"
    "{\"repeat\":\"once\",\"days\":0,\"year\":2027,\"day\":15,\"month\":3,\"h\":16,\"m\":30,\"countdown\":0,"
    "\"text\":\"DENTIST\"},"
    "{\"repeat\":\"days\",\"days\":18,\"year\":0,\"day\":0,\"month\":0,\"h\":18,\"m\":0,\"countdown\":0,"
    "\"text\":\"GYM\"}]}",
    buffer);
}

static void test_eight_long_reminders_fit_the_reply() {
  Reminder reminders[SETTINGS_MAX_REMINDERS];
  for (Reminder& r : reminders) {
    r = { ONCE, 2135, 31, 12, 23, 59, 255, "" };
    memset(r.text, '"', REMINDER_TEXT_SIZE - 1);  // each one doubles in the JSON
    r.text[REMINDER_TEXT_SIZE - 1] = '\0';
  }
  char buffer[2048];  // the reply buffer of WebUi.cpp
  JsonOut out(buffer, sizeof(buffer));
  writeRemindersJson(out, reminders, SETTINGS_MAX_REMINDERS, 4294967295UL);  // the longest version too
  TEST_ASSERT_TRUE(out.ok());
}

// ---------------------------------------------------------------------------
// The board (GET /api/system)
// ---------------------------------------------------------------------------

static SystemView sampleSystem() {
  SystemView v = {};
  v.chip = "ESP32-S3";
  v.revision = 2;  // v0.2
  v.cores = 2;
  v.cpuMhz = 240;
  v.temperature = 41.46f;
  v.flashSize = 4194304;
  v.flashMhz = 80;
  v.psramSize = 2097152;
  v.psramFree = 2090000;
  v.heapSize = 327680;
  v.freeHeap = 182340;
  v.heapMin = 150000;
  v.heapBlock = 110000;
  v.stackSize = 8192;
  v.stackMin = 5376;
  v.appSize = 1142228;
  v.appSlot = 2031616;
  v.slot = "app1";
  v.updateMax = 2031616;
  v.sdk = "v5.5.1";
  v.core = "3.3.0";
  const uint8_t mac[6] = { 0xAA, 0xBB, 0xCC, 0x0D, 0xEE, 0xFF };
  memcpy(v.mac, mac, sizeof(mac));
  v.reset = RESET_POWER_ON;
  v.gpsBaud = 9600;
  v.gpsChars = 123456;
  v.gpsGood = 1000;
  v.gpsBad = 2;
  v.light = 512;
  v.lightMax = 1023;
  return v;
}

static void test_system_json() {
  char buffer[900];
  JsonOut out(buffer, sizeof(buffer));
  writeSystemJson(out, sampleSystem());
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"chip\":\"ESP32-S3\",\"rev\":\"0.2\",\"cores\":2,\"mhz\":240,\"temp\":41.5,\"flash\":4194304,\"flashMhz\":80,"
    "\"psram\":2097152,\"psramFree\":2090000,\"heapSize\":327680,\"heap\":182340,\"heapMin\":150000,"
    "\"heapBlock\":110000,\"stackSize\":8192,\"stackMin\":5376,\"app\":1142228,\"appSlot\":2031616,\"slot\":\"app1\",\"trial\":false,"
    "\"rolledBack\":false,\"saveFailing\":false,\"saveFailures\":0,\"updateMax\":2031616,\"sdk\":\"v5.5.1\","
    "\"core\":\"3.3.0\","
    "\"mac\":\"AA:BB:CC:0D:EE:FF\",\"reset\":\"power on\","
    "\"gpsBaud\":9600,\"gpsChars\":123456,\"gpsGood\":1000,\"gpsBad\":2,\"light\":512,\"lightMax\":1023}",
    buffer);
}

static void test_system_json_writes_null_for_what_the_board_cannot_tell() {
  SystemView v = sampleSystem();
  v.chip = "ESP8266EX";
  v.revision = NO_REVISION;
  v.slot = nullptr;
  v.temperature = NAN;
  v.heapSize = -1;
  v.heapMin = -1;
  v.light = -1;
  char buffer[900];
  JsonOut out(buffer, sizeof(buffer));
  writeSystemJson(out, v);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "{\"chip\":\"ESP8266EX\",\"rev\":\"\",\"cores\":2,\"mhz\":240,\"temp\":null,"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"heapSize\":null,\"heap\":182340,\"heapMin\":null,\"heapBlock\":110000,"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"slot\":null,\"trial\":false,\"rolledBack\":false,"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"light\":null,\"lightMax\":1023}"));
}

static void test_system_json_tells_the_firmware_trial() {
  SystemView v = sampleSystem();
  v.trial = true;
  v.rolledBack = true;
  char buffer[900];
  JsonOut out(buffer, sizeof(buffer));
  writeSystemJson(out, v);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"slot\":\"app1\",\"trial\":true,\"rolledBack\":true,"));
}

static void test_system_json_tells_the_failed_settings_saves() {
  SystemView v = sampleSystem();
  v.saveFailing = true;
  v.saveFailures = 65535;
  char buffer[900];
  JsonOut out(buffer, sizeof(buffer));
  writeSystemJson(out, v);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"rolledBack\":false,\"saveFailing\":true,\"saveFailures\":65535,\"updateMax\":"));
}

static void test_system_json_names_each_reset_and_rounds_the_temperature() {
  const char* const names[] = {
    "unknown",  "power on",   "restart",      "panic",          "watchdog",
    "brownout", "deep sleep", "external pin", "reset over USB", "unknown",
  };
  char buffer[900];
  char expected[40];
  for (uint8_t reset = RESET_UNKNOWN; reset <= RESET_USB + 1; reset++) {
    SystemView v = sampleSystem();
    v.reset = reset;
    JsonOut out(buffer, sizeof(buffer));
    writeSystemJson(out, v);
    snprintf(expected, sizeof(expected), "\"reset\":\"%s\",", names[reset]);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(buffer, expected), expected);
  }

  const float temps[] = { 53.333f, -5.04f, 0.0f, 120.0f };
  const char* const written[] = { "\"temp\":53.3,", "\"temp\":-5,", "\"temp\":0,", "\"temp\":120," };
  for (uint8_t i = 0; i < 4; i++) {
    SystemView v = sampleSystem();
    v.temperature = temps[i];
    JsonOut out(buffer, sizeof(buffer));
    writeSystemJson(out, v);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(buffer, written[i]), written[i]);
  }

  SystemView v = sampleSystem();
  v.revision = 301;  // v3.1
  JsonOut out(buffer, sizeof(buffer));
  writeSystemJson(out, v);
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"rev\":\"3.1\","));
}

static void test_system_json_fits_the_reply_with_long_texts_and_big_numbers() {
  static char longText[65];
  memset(longText, '"', 64);  // each one doubles in the JSON
  longText[64] = '\0';
  SystemView v = sampleSystem();
  v.chip = longText;
  v.sdk = longText;
  v.core = longText;
  v.revision = 65534;
  v.cores = 255;
  v.cpuMhz = 65535;
  v.temperature = -12345.6f;
  v.flashSize = v.psramSize = v.psramFree = v.freeHeap = v.heapBlock = v.stackSize = v.stackMin = 4294967295UL;
  v.appSize = v.appSlot = v.updateMax = v.gpsBaud = v.gpsChars = v.gpsGood = v.gpsBad = 4294967295UL;
  v.slot = longText;
  v.trial = v.rolledBack = true;
  v.heapSize = v.heapMin = 2147483647L;
  v.flashMhz = v.lightMax = 65535;
  v.light = 32767;
  v.reset = RESET_PIN;
  char buffer[2048];  // the reply buffer of WebUi.cpp
  JsonOut out(buffer, sizeof(buffer));
  writeSystemJson(out, v);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"gpsChars\":4294967295,"));
}

// The S3 board's own pins (platformio.ini and the variant's SPI pins), in PinRole order
static const int8_t S3_PINS[PIN_ROLES] = { 11, 12, 10, 6, 4, 5, 1 };

static void test_pins_json() {
  const int8_t inUse[PIN_ROLES] = { 11, 13, 10, 6, 4, 5, 2 };
  PinsView v = { CHIP_ESP32S3, inUse, S3_PINS, false, 4 };
  char buffer[2048];  // the reply buffer of WebUi.cpp
  JsonOut out(buffer, sizeof(buffer));
  writePinsJson(out, v);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "{\"trial\":false,\"modules\":4,\"pins\":[{\"key\":\"din\","
                                      "\"name\":\"Matrix DIN\",\"pin\":11,\"board\":11,\"options\":[1,2,4,5,6,"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "{\"key\":\"clk\",\"name\":\"Matrix CLK\",\"pin\":13,\"board\":12,"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "{\"key\":\"ldr\",\"name\":\"Light sensor\",\"pin\":2,\"board\":1,"
                                      "\"options\":[1,2,4,5,6,7,8,9,10]}]}"));
}

static void test_pins_json_fits_the_reply_on_every_chip() {
  // The S2 offers the most pins
  const int8_t s2[PIN_ROLES] = { 11, 7, 12, 4, 5, 9, 3 };
  PinsView v = { CHIP_ESP32S2, s2, s2, true, 255 };
  char buffer[2048];
  JsonOut out(buffer, sizeof(buffer));
  writePinsJson(out, v);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_LESS_THAN_UINT32(1400, out.length());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "{\"trial\":true,\"modules\":255,"));

  // The D1 mini: one choice for the fixed ones
  const int8_t d1[PIN_ROLES] = { 13, 14, 15, 4, 0, 5, 17 };
  PinsView d = { CHIP_ESP8266, d1, d1, false, 4 };
  JsonOut small(buffer, sizeof(buffer));
  writePinsJson(small, d);
  TEST_ASSERT_TRUE(small.ok());
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"pin\":13,\"board\":13,\"options\":[13]}"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"pin\":17,\"board\":17,\"options\":[17]}]}"));
}

static void test_ha_json_never_has_the_password() {
  Settings s = configDefaults();
  s.haOn = 1;
  strcpy(s.haHost, "192.168.1.20");
  strcpy(s.haUser, "clock");
  strcpy(s.haPassword, "mqtt-secret");
  HaView view = { &s, HA_STATE_ONLINE, 45, nullptr, "1a2b" };
  char buffer[300];
  JsonOut out(buffer, sizeof(buffer));
  writeHaJson(out, view);
  TEST_ASSERT_EQUAL_STRING(
    "{\"on\":true,\"host\":\"192.168.1.20\",\"port\":1883,\"user\":\"clock\",\"password\":true,"
    "\"state\":\"online\",\"retry\":0,\"error\":\"\",\"device\":\"gps_clock_1a2b\"}",
    buffer);
  TEST_ASSERT_NULL(strstr(buffer, "mqtt-secret"));

  // Waiting after a failure: the seconds to the next try, and why it failed
  s.haPassword[0] = '\0';
  view.state = HA_STATE_WAITING;
  view.error = F("The broker did not answer.");
  JsonOut again(buffer, sizeof(buffer));
  writeHaJson(again, view);
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"password\":false,\"state\":\"waiting\",\"retry\":45,\"error\":\"The broker did not answer.\""));

  // The longest values fit the reply buffer the board uses
  memset(s.haHost, 'h', HA_HOST_SIZE - 1);
  memset(s.haUser, '"', HA_LOGIN_SIZE - 1);  // each one escaped: 2 bytes
  s.haPort = 65535;
  view.error = F("The broker refused the connection (code 5).");
  char reply[512];
  JsonOut longest(reply, sizeof(reply));
  writeHaJson(longest, view);
  TEST_ASSERT_TRUE(longest.ok());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_state_json);
  RUN_TEST(test_state_json_without_time_or_alarm);
  RUN_TEST(test_settings_json_never_has_the_password_or_pin);
  RUN_TEST(test_wifi_json);
  RUN_TEST(test_wifi_json_lists_only_the_networks_that_fit);
  RUN_TEST(test_state_json_with_a_message);
  RUN_TEST(test_alarms_json);
  RUN_TEST(test_reminders_json);
  RUN_TEST(test_eight_long_reminders_fit_the_reply);
  RUN_TEST(test_system_json);
  RUN_TEST(test_system_json_writes_null_for_what_the_board_cannot_tell);
  RUN_TEST(test_system_json_tells_the_firmware_trial);
  RUN_TEST(test_system_json_tells_the_failed_settings_saves);
  RUN_TEST(test_system_json_names_each_reset_and_rounds_the_temperature);
  RUN_TEST(test_system_json_fits_the_reply_with_long_texts_and_big_numbers);
  RUN_TEST(test_pins_json);
  RUN_TEST(test_pins_json_fits_the_reply_on_every_chip);
  RUN_TEST(test_ha_json_never_has_the_password);
  return UNITY_END();
}
