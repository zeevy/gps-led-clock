// Unit tests for the web UI code in lib/ClockLogic: the JSON replies, the forms, the PIN
// gate, the WebSocket parts, the next alarm and the POST size limit.
// They run on the PC: pio test -e native

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "../../include/core/web_limits.h"
#include "AccessPin.h"
#include "ClockLogic.h"
#include "Events.h"
#include "LightSensor.h"
#include "Message.h"
#include "Settings.h"
#include "WebForm.h"
#include "WebJson.h"
#include "WebSocketText.h"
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
// JsonOut
// ---------------------------------------------------------------------------

static void test_json_out_writes_nested_values_with_commas() {
  char buffer[160];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text("a", "x");
  out.number("n", -42);
  out.boolean("b", true);
  out.null("z");
  out.beginObject("o");
  out.number("k", 1);
  out.endObject();
  out.beginArray("list");
  out.number(nullptr, 1);
  out.text(nullptr, "two");
  out.beginObject();
  out.boolean("t", false);
  out.endObject();
  out.endArray();
  out.beginArray("empty");
  out.endArray();
  out.endObject();
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"a\":\"x\",\"n\":-42,\"b\":true,\"z\":null,\"o\":{\"k\":1},\"list\":[1,\"two\",{\"t\":false}],\"empty\":[]}",
    buffer);
  TEST_ASSERT_EQUAL_UINT32(strlen(buffer), out.length());
}

static void test_json_out_escapes_text() {
  char buffer[64];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text("s", "a\"b\\c\n\x01" "\xC3\xA9");
  out.endObject();
  TEST_ASSERT_EQUAL_STRING("{\"s\":\"a\\\"b\\\\c\\u000a\\u0001\xC3\xA9\"}", buffer);
}

static void test_json_out_decimals() {
  char buffer[96];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.decimal("a", 17.385f);
  out.decimal("b", 78.0f);
  out.decimal("c", -33.8688f);
  out.decimal("d", -0.00004f);  // rounds to 0
  out.decimal("e", NAN);
  out.decimal("f", 0.5f);
  out.endObject();
  TEST_ASSERT_EQUAL_STRING("{\"a\":17.385,\"b\":78,\"c\":-33.8688,\"d\":0,\"e\":null,\"f\":0.5}", buffer);
}

static void test_json_out_says_when_it_does_not_fit() {
  char buffer[10];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text("long", "more than ten");
  out.endObject();
  TEST_ASSERT_FALSE(out.ok());
  TEST_ASSERT_EQUAL_UINT32(9, strlen(buffer));  // cut short, still ends with its end mark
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
  v.wifi = "online";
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
  writeSettingsJson(out, s, true);
  TEST_ASSERT_EQUAL_STRING(
    "{\"zone\":\"Asia/Kolkata\",\"rule\":\"IST-5:30\",\"h24\":true,\"dayBri\":10,\"nightBri\":5,"
    "\"briMode\":\"sun\",\"nightFrom\":21,\"nightTo\":7,\"chime\":false,\"infoEvery\":150,"
    "\"welcome\":\"Arduino 32x8 GPS Clock\",\"saving\":false,\"ha\":false,\"lat\":17.385,\"lon\":78.4867}",
    buffer);
  TEST_ASSERT_NULL(strstr(buffer, "secret123"));
  TEST_ASSERT_NULL(strstr(buffer, "482913"));

  s.latitude = NAN;
  s.longitude = NAN;
  JsonOut again(buffer, sizeof(buffer));
  writeSettingsJson(again, s, false);
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"lat\":null,\"lon\":null}"));
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"h24\":false,"));
}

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
  WifiView view = { "Home", "online", "192.168.1.23", "gps-clock-1a2b", -61, SCAN_DONE, 2, netAt, &nets };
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
  WifiView view = { "Home", "online", "192.168.1.23", "gps-clock-1a2b", -61, SCAN_DONE, WIFI_NETS_MAX, oddNetAt, name };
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
// Forms
// ---------------------------------------------------------------------------

static void test_font_safe_text() {
  char out[33];
  TEST_ASSERT_EQUAL_UINT32(11, fontSafeText(out, sizeof(out), "Hello World"));
  TEST_ASSERT_EQUAL_STRING("Hello World", out);
  // Curly quotes, an en dash and the ellipsis from a phone keyboard
  fontSafeText(out, sizeof(out), "\xE2\x80\x9CHi\xE2\x80\x9D \xE2\x80\x93 it\xE2\x80\x99s\xE2\x80\xA6");
  TEST_ASSERT_EQUAL_STRING("\"Hi\" - it's...", out);
  // An emoji, a tab, an e with an accent and a broken byte are dropped
  fontSafeText(out, sizeof(out), "A\xF0\x9F\x98\x80" "B\tC\xC3\xA9" "D\xC3");
  TEST_ASSERT_EQUAL_STRING("ABCD", out);
  // Too long: cut short, and the whole length is given
  char small[5];
  TEST_ASSERT_EQUAL_UINT32(6, fontSafeText(small, sizeof(small), "ABCDEF"));
  TEST_ASSERT_EQUAL_STRING("ABCD", small);
}

static bool applyForm(const FormField* fields, uint8_t count, Settings* s, bool* h24, uint16_t* changed,
                      const char** error) {
  return applySettingsForm(fields, count, s, h24, changed, error);
}

static void test_settings_form_applies_every_field() {
  Settings s = configDefaults();
  bool h24 = false;
  uint16_t changed = 0;
  const char* error = nullptr;
  FormField fields[] = {
    { "zone", "Australia/Sydney" }, { "rule", "AEST-10AEDT,M10.1.0,M4.1.0/3" }, { "h24", "1" },
    { "dayBri", "15" }, { "nightBri", "0" }, { "briMode", "ldr" }, { "nightFrom", "22" }, { "nightTo", "6" },
    { "chime", "1" }, { "infoEvery", "300" }, { "welcome", "Hi \xE2\x80\x93 there" }, { "saving", "1" },
    { "lat", "-33.8688" }, { "lon", "151.2093" },
  };
  TEST_ASSERT_TRUE(applyForm(fields, 14, &s, &h24, &changed, &error));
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
  TEST_ASSERT_EQUAL_FLOAT(-33.8688f, s.latitude);
  TEST_ASSERT_EQUAL_FLOAT(151.2093f, s.longitude);
  TEST_ASSERT_EQUAL_HEX16(CHANGED_ZONE | CHANGED_FORMAT | CHANGED_BRIGHTNESS | CHANGED_CHIME | CHANGED_INFO |
                            CHANGED_WELCOME | CHANGED_POWER | CHANGED_POSITION,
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
  const char* error = nullptr;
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
  const char* error = nullptr;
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
  const char* error = nullptr;

  TEST_ASSERT_TRUE(wifiFormLogin("Home", nullptr, saved, name, pass, &error));  // the same network, no password typed
  TEST_ASSERT_EQUAL_STRING("Home", name);
  TEST_ASSERT_EQUAL_STRING("secret123", pass);

  TEST_ASSERT_TRUE(wifiFormLogin("Home", "newpass99", saved, name, pass, &error));
  TEST_ASSERT_EQUAL_STRING("newpass99", pass);

  TEST_ASSERT_TRUE(wifiFormLogin("Cafe", nullptr, saved, name, pass, &error));  // a new name with none: open
  TEST_ASSERT_EQUAL_STRING("Cafe", name);
  TEST_ASSERT_EQUAL_STRING("", pass);

  TEST_ASSERT_FALSE(wifiFormLogin("Cafe", "short", saved, name, pass, &error));
  TEST_ASSERT_EQUAL_STRING(WIFI_LOGIN_ERROR, error);  // the same text as the setup page
  TEST_ASSERT_FALSE(wifiFormLogin("", nullptr, saved, name, pass, &error));
  TEST_ASSERT_FALSE(wifiFormLogin(nullptr, nullptr, saved, name, pass, &error));
  TEST_ASSERT_FALSE(wifiFormLogin("123456789012345678901234567890123", "password1", saved, name, pass, &error));
}

static void test_phone_time() {
  uint32_t utc = 0;
  uint16_t ms = 0;
  const char* error = nullptr;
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

// ---------------------------------------------------------------------------
// PIN, WebSocket, next alarm, light sensor, POST limit
// ---------------------------------------------------------------------------

static void test_pin_format_and_parse() {
  char text[ACCESS_PIN_DIGITS + 1];
  accessPinFormat(4217, text);
  TEST_ASSERT_EQUAL_STRING("004217", text);
  accessPinFormat(999999, text);
  TEST_ASSERT_EQUAL_STRING("999999", text);
  uint32_t pin = 1;
  TEST_ASSERT_TRUE(accessPinParse("000000", &pin));
  TEST_ASSERT_EQUAL_UINT32(0, pin);
  TEST_ASSERT_TRUE(accessPinParse("482913", &pin));
  TEST_ASSERT_EQUAL_UINT32(482913, pin);
  TEST_ASSERT_FALSE(accessPinParse("48291", &pin));
  TEST_ASSERT_FALSE(accessPinParse("4829130", &pin));
  TEST_ASSERT_FALSE(accessPinParse("48a913", &pin));
  TEST_ASSERT_FALSE(accessPinParse("", &pin));
  TEST_ASSERT_FALSE(accessPinParse(nullptr, &pin));
  TEST_ASSERT_EQUAL_UINT32(234567, accessPinFromRandom(1234567));
}

static void test_pin_gate_locks_after_5_wrong_tries() {
  AccessPinGate gate;
  uint32_t now = 0xFFFFF000UL;  // the lock runs across the millis() wrap
  for (int i = 0; i < 4; i++) TEST_ASSERT_FALSE(gate.check(111111, 222222, now));
  TEST_ASSERT_FALSE(gate.isLocked(now));
  TEST_ASSERT_TRUE(gate.check(111111, 111111, now));  // a right one clears the count
  for (int i = 0; i < 5; i++) TEST_ASSERT_FALSE(gate.check(111111, 222222, now));
  TEST_ASSERT_TRUE(gate.isLocked(now));
  TEST_ASSERT_EQUAL_UINT32(60000, gate.retryAfterMs(now));
  TEST_ASSERT_FALSE(gate.check(111111, 111111, now + 59999));  // locked: even the right PIN
  TEST_ASSERT_EQUAL_UINT32(1, gate.retryAfterMs(now + 59999));
  TEST_ASSERT_FALSE(gate.isLocked(now + 60000));
  TEST_ASSERT_EQUAL_UINT32(0, gate.retryAfterMs(now + 60000));
  TEST_ASSERT_FALSE(gate.check(111111, 222222, now + 60000));  // a clean count after the lock
  TEST_ASSERT_FALSE(gate.isLocked(now + 60000));
  TEST_ASSERT_TRUE(gate.check(111111, 111111, now + 60001));
}

static void test_pin_gate_lock_does_not_come_back_weeks_later() {
  AccessPinGate gate;
  uint32_t now = 1000;
  for (int i = 0; i < 5; i++) gate.check(111111, 222222, now);
  TEST_ASSERT_TRUE(gate.isLocked(now));
  // Nobody tries again for 25 days, past the point where a signed compare turns over
  uint32_t later = now + 0x80000000UL + 5000;
  TEST_ASSERT_FALSE(gate.isLocked(later));
  TEST_ASSERT_EQUAL_UINT32(0, gate.retryAfterMs(later));
  TEST_ASSERT_TRUE(gate.check(111111, 111111, later));
}

static void test_pin_gate_lock_doubles_up_to_an_hour() {
  AccessPinGate gate;
  uint32_t now = 1000;
  const uint32_t expected[] = { 60000, 120000, 240000, 480000, 960000, 1920000, 3600000, 3600000 };
  for (uint32_t lockMs : expected) {
    for (int i = 0; i < 5; i++) gate.check(111111, 222222, now);
    TEST_ASSERT_TRUE(gate.isLocked(now));
    TEST_ASSERT_EQUAL_UINT32(lockMs, gate.retryAfterMs(now));
    now += lockMs;
  }
  TEST_ASSERT_TRUE(gate.check(111111, 111111, now));  // a right PIN starts again at 1 minute
  for (int i = 0; i < 5; i++) gate.check(111111, 222222, now);
  TEST_ASSERT_EQUAL_UINT32(60000, gate.retryAfterMs(now));
}

static void test_websocket_accept_key_from_rfc_6455() {
  char input[WS_HASH_INPUT_LENGTH + 1];
  TEST_ASSERT_TRUE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ==", input, sizeof(input)));
  TEST_ASSERT_EQUAL_STRING("dGhlIHNhbXBsZSBub25jZQ==258EAFA5-E914-47DA-95CA-C5AB0DC85B11", input);
  // The SHA-1 of that text, from RFC 6455 section 1.3
  const uint8_t digest[WS_DIGEST_LENGTH] = { 0xb3, 0x7a, 0x4f, 0x2c, 0xc0, 0x62, 0x4f, 0x16, 0x90, 0xf6,
                                             0x46, 0x06, 0xcf, 0x38, 0x59, 0x45, 0xb2, 0xbe, 0xc4, 0xea };
  char accept[WS_ACCEPT_LENGTH + 1];
  wsAcceptKey(digest, accept);
  TEST_ASSERT_EQUAL_STRING("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", accept);

  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ=", input, sizeof(input)));   // too short
  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ.=", input, sizeof(input)));  // no padding
  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbX*sZSBub25jZQ==", input, sizeof(input)));  // not base 64
  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ==", input, sizeof(input) - 1));
  TEST_ASSERT_FALSE(wsHashInput(nullptr, input, sizeof(input)));
}

static void test_websocket_frames() {
  uint8_t head[WS_HEADER_MAX];
  TEST_ASSERT_EQUAL_UINT32(2, wsTextHeader(125, head));
  TEST_ASSERT_EQUAL_HEX8(0x81, head[0]);
  TEST_ASSERT_EQUAL_HEX8(125, head[1]);
  TEST_ASSERT_EQUAL_UINT32(4, wsTextHeader(600, head));
  TEST_ASSERT_EQUAL_HEX8(126, head[1]);
  TEST_ASSERT_EQUAL_HEX8(0x02, head[2]);
  TEST_ASSERT_EQUAL_HEX8(0x58, head[3]);
  TEST_ASSERT_EQUAL_UINT32(0, wsTextHeader(65536, head));

  const uint8_t close[] = { 0x88, 0x80 };
  const uint8_t text[] = { 0x81, 0x80 };
  TEST_ASSERT_TRUE(wsIsClose(close, sizeof(close)));
  TEST_ASSERT_FALSE(wsIsClose(text, sizeof(text)));
  TEST_ASSERT_FALSE(wsIsClose(close, 0));
}

static void test_next_alarm() {
  // Sunday 2026-12-06 at 07:00
  uint32_t sunday7 = secondsSince2000(2026, 12, 6, 7, 0, 0);
  uint16_t today = sunday7 / 86400;
  const AlarmSetting alarms[] = { { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND }, { 5, 0, 0 } };
  AlarmState states[3];
  NextAlarm next;

  TEST_ASSERT_TRUE(nextAlarm(alarms, states, 3, sunday7, &next));
  TEST_ASSERT_EQUAL_UINT8(8, next.hour);  // today at 08:00
  TEST_ASSERT_EQUAL_UINT8(0, next.minute);
  TEST_ASSERT_EQUAL_UINT8(0, next.daysAhead);

  states[1].doneDay = today;  // stopped for today: Monday 06:30 comes first
  TEST_ASSERT_TRUE(nextAlarm(alarms, states, 3, sunday7, &next));
  TEST_ASSERT_EQUAL_UINT8(6, next.hour);
  TEST_ASSERT_EQUAL_UINT8(30, next.minute);
  TEST_ASSERT_EQUAL_UINT8(1, next.daysAhead);

  // Only a Sunday alarm, at 07:00 exactly: it is ringing now, so the next is in a week
  const AlarmSetting weekly[] = { { 7, 0, SUNDAY } };
  AlarmState one[1];
  TEST_ASSERT_TRUE(nextAlarm(weekly, one, 1, sunday7, &next));
  TEST_ASSERT_EQUAL_UINT8(7, next.daysAhead);

  // An alarm with no days never rings
  TEST_ASSERT_FALSE(nextAlarm(alarms + 2, states + 2, 1, sunday7, &next));
  TEST_ASSERT_FALSE(nextAlarm(alarms, states, 0, sunday7, &next));
}

static void test_light_sensor_new_range() {
  LightSensor sensor(100, 700, 5, 10);
  TEST_ASSERT_EQUAL_UINT8(10, sensor.update(1023));  // daylight: the highest
  sensor.setRange(0, 15);
  TEST_ASSERT_EQUAL_UINT8(15, sensor.update(1023));  // the same light on the new scale
  sensor.setRange(3, 2);                              // high under low: both low
  TEST_ASSERT_EQUAL_UINT8(3, sensor.update(1023));
}

static void test_post_body_limit() {
  TEST_ASSERT_FALSE(webPostBodyTooLarge(0, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_FALSE(webPostBodyTooLarge(2048, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_TRUE(webPostBodyTooLarge(2049, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_TRUE(webPostBodyTooLarge(-1, WEB_MAX_POST_BODY_BYTES));
  TEST_ASSERT_TRUE(webPostBodyTooLarge(0x7FFFFFFFL, WEB_MAX_POST_BODY_BYTES));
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
  writeAlarmsJson(out, alarms, 2);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"max\":8,\"alarms\":[{\"h\":6,\"m\":30,\"days\":62,\"on\":true},{\"h\":8,\"m\":0,\"days\":65,\"on\":false}]}",
    buffer);

  JsonOut none(buffer, sizeof(buffer));
  writeAlarmsJson(none, alarms, 0);
  TEST_ASSERT_EQUAL_STRING("{\"max\":8,\"alarms\":[]}", buffer);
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
  writeRemindersJson(out, reminders, 4);
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"max\":8,\"reminders\":["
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
  writeRemindersJson(out, reminders, SETTINGS_MAX_REMINDERS);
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
    "\"heapBlock\":110000,\"app\":1142228,\"appSlot\":2031616,\"slot\":\"app1\",\"trial\":false,"
    "\"rolledBack\":false,\"updateMax\":2031616,\"sdk\":\"v5.5.1\",\"core\":\"3.3.0\","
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
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"slot\":\"app1\",\"trial\":true,\"rolledBack\":true,\"updateMax\":2031616,"));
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
  v.flashSize = v.psramSize = v.psramFree = v.freeHeap = v.heapBlock = 4294967295UL;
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
  const char* error = nullptr;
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
  const char* error = nullptr;
  TEST_ASSERT_FALSE_MESSAGE(applyAlarmsForm(fields, count, alarms, &size, &error), expected);
  TEST_ASSERT_EQUAL_STRING(expected, error);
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
  const char* error = nullptr;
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
  const char* error = nullptr;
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
  const char* error = nullptr;
  TEST_ASSERT_FALSE(applyRemindersForm(nine, 1, reminders, &size, &error));
  TEST_ASSERT_EQUAL_STRING("Up to 8 reminders.", error);
}

static void test_message_form() {
  char text[REMINDER_TEXT_SIZE];
  uint8_t minutes = 99;
  const char* error = nullptr;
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
    TEST_ASSERT_EQUAL_STRING("Repeat it for 0 to 60 minutes.", error);
  }
  const char* badText[] = { nullptr, "", "\xF0\x9F\x98\x80", "123456789012345678901234567890123" };
  for (const char* t : badText) {
    error = nullptr;
    TEST_ASSERT_FALSE(messageForm(t, "1", text, &minutes, &error));
    TEST_ASSERT_EQUAL_STRING("Type a message of 1 to 32 characters.", error);
  }
}

static void test_ha_json_never_has_the_password() {
  Settings s = configDefaults();
  s.haOn = 1;
  strcpy(s.haHost, "192.168.1.20");
  strcpy(s.haUser, "clock");
  strcpy(s.haPassword, "mqtt-secret");
  HaView view = { &s, HA_STATE_ONLINE, 45, "", "1a2b" };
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
  view.error = "The broker did not answer.";
  JsonOut again(buffer, sizeof(buffer));
  writeHaJson(again, view);
  TEST_ASSERT_NOT_NULL(strstr(buffer, "\"password\":false,\"state\":\"waiting\",\"retry\":45,\"error\":\"The broker did not answer.\""));

  // The longest values fit the reply buffer the board uses
  memset(s.haHost, 'h', HA_HOST_SIZE - 1);
  memset(s.haUser, '"', HA_LOGIN_SIZE - 1);  // each one escaped: 2 bytes
  s.haPort = 65535;
  view.error = "The broker refused the connection (code 5).";
  char reply[512];
  JsonOut longest(reply, sizeof(reply));
  writeHaJson(longest, view);
  TEST_ASSERT_TRUE(longest.ok());
}

static void test_ha_form_saves_only_what_was_sent() {
  Settings s = configDefaults();
  strcpy(s.haPassword, "old");
  s.powerSaving = 1;
  FormField fields[] = { { "on", "1" }, { "host", "homeassistant.lan" }, { "port", "8883" }, { "user", "clock" } };
  uint16_t changed = 0;
  const char* error = nullptr;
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
    const char* error = nullptr;
    TEST_ASSERT_FALSE_MESSAGE(applyHaForm(field, 1, &s, &changed, &error), c.value);
    TEST_ASSERT_NOT_NULL(error);
    TEST_ASSERT_EQUAL_MEMORY(&before, &s, sizeof(Settings));
  }

  Settings s = configDefaults();
  FormField onWithoutBroker[] = { { "on", "1" } };
  uint16_t changed = 0;
  const char* error = nullptr;
  TEST_ASSERT_FALSE(applyHaForm(onWithoutBroker, 1, &s, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("Set the broker first.", error);

  FormField good[] = { { "host", longHost }, { "user", "a b!~" }, { "password", "p@ss w0rd" } };
  TEST_ASSERT_TRUE(applyHaForm(good, 3, &s, &changed, &error));
  FormField ip[] = { { "host", "192.168.1.20" }, { "on", "1" } };
  TEST_ASSERT_TRUE(applyHaForm(ip, 2, &s, &changed, &error));
}

static void test_power_saving_stays_off_with_home_assistant() {
  Settings s = configDefaults();
  s.haOn = 1;
  strcpy(s.haHost, "broker.lan");
  bool h24 = true;
  FormField fields[] = { { "saving", "1" } };
  uint16_t changed = 0;
  const char* error = nullptr;
  TEST_ASSERT_FALSE(applySettingsForm(fields, 1, &s, &h24, &changed, &error));
  TEST_ASSERT_EQUAL_STRING("Power saving stays off while Home Assistant is on.", error);
  TEST_ASSERT_EQUAL_UINT8(0, s.powerSaving);

  FormField offAgain[] = { { "saving", "0" } };  // off is always fine
  TEST_ASSERT_TRUE(applySettingsForm(offAgain, 1, &s, &h24, &changed, &error));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_json_out_writes_nested_values_with_commas);
  RUN_TEST(test_json_out_escapes_text);
  RUN_TEST(test_json_out_decimals);
  RUN_TEST(test_json_out_says_when_it_does_not_fit);
  RUN_TEST(test_state_json);
  RUN_TEST(test_state_json_without_time_or_alarm);
  RUN_TEST(test_settings_json_never_has_the_password_or_pin);
  RUN_TEST(test_networks_strongest_first_each_name_once);
  RUN_TEST(test_wifi_json);
  RUN_TEST(test_wifi_json_lists_only_the_networks_that_fit);
  RUN_TEST(test_font_safe_text);
  RUN_TEST(test_settings_form_applies_every_field);
  RUN_TEST(test_settings_form_refuses_bad_values_and_changes_nothing);
  RUN_TEST(test_settings_form_with_unknown_fields_only_changes_nothing);
  RUN_TEST(test_wifi_form_keeps_or_replaces_the_password);
  RUN_TEST(test_phone_time);
  RUN_TEST(test_pin_format_and_parse);
  RUN_TEST(test_pin_gate_locks_after_5_wrong_tries);
  RUN_TEST(test_pin_gate_lock_doubles_up_to_an_hour);
  RUN_TEST(test_pin_gate_lock_does_not_come_back_weeks_later);
  RUN_TEST(test_websocket_accept_key_from_rfc_6455);
  RUN_TEST(test_websocket_frames);
  RUN_TEST(test_next_alarm);
  RUN_TEST(test_light_sensor_new_range);
  RUN_TEST(test_post_body_limit);
  RUN_TEST(test_state_json_with_a_message);
  RUN_TEST(test_alarms_json);
  RUN_TEST(test_reminders_json);
  RUN_TEST(test_eight_long_reminders_fit_the_reply);
  RUN_TEST(test_system_json);
  RUN_TEST(test_system_json_writes_null_for_what_the_board_cannot_tell);
  RUN_TEST(test_system_json_tells_the_firmware_trial);
  RUN_TEST(test_system_json_names_each_reset_and_rounds_the_temperature);
  RUN_TEST(test_system_json_fits_the_reply_with_long_texts_and_big_numbers);
  RUN_TEST(test_pins_json);
  RUN_TEST(test_pins_json_fits_the_reply_on_every_chip);
  RUN_TEST(test_pins_form_saves_only_what_moved);
  RUN_TEST(test_pins_form_refuses_a_bad_set_and_says_which_job);
  RUN_TEST(test_alarms_form_reads_the_whole_list);
  RUN_TEST(test_alarms_form_refuses_bad_lists_and_changes_nothing);
  RUN_TEST(test_reminders_form_reads_each_kind);
  RUN_TEST(test_reminders_form_refuses_bad_reminders_and_changes_nothing);
  RUN_TEST(test_message_form);
  RUN_TEST(test_ha_json_never_has_the_password);
  RUN_TEST(test_ha_form_saves_only_what_was_sent);
  RUN_TEST(test_ha_form_refuses_bad_values);
  RUN_TEST(test_power_saving_stays_off_with_home_assistant);
  return UNITY_END();
}
