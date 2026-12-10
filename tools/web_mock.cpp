// Writes the replies the web page's tests use (web/mock/*.json) with the firmware's own
// JSON writers, and the limits the page checks its forms against (limits.json) from the
// firmware's constants, so the page and the firmware cannot drift apart.
// tools/web_mock.py builds and runs it.
//
// The clock in these replies: an ESP32 DevKit on the home Wi-Fi in India, 15:30 local
// time from the GPS, one alarm tomorrow at 06:30, the matrix showing 15:30.

#include <stdio.h>
#include <string.h>

#include "AccessPin.h"
#include "ClockLogic.h"
#include "Settings.h"
#include "WebJson.h"

// The digits of the matrix font (Adafruit GFX glcdfont): 5 columns, the lowest bit at the top
static const unsigned char DIGITS[10][5] = {
  { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0x00, 0x42, 0x7F, 0x40, 0x00 }, { 0x72, 0x49, 0x49, 0x49, 0x46 },
  { 0x21, 0x41, 0x49, 0x4D, 0x33 }, { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 },
  { 0x3C, 0x4A, 0x49, 0x49, 0x31 }, { 0x41, 0x21, 0x11, 0x09, 0x07 }, { 0x36, 0x49, 0x49, 0x49, 0x36 },
  { 0x46, 0x49, 0x49, 0x29, 0x1E },
};

static void pixel(uint8_t* frame, int x, int y) {
  frame[y * 4 + x / 8] |= 0x80 >> (x % 8);
}

static void digit(uint8_t* frame, int x, int value) {
  for (int column = 0; column < 5; column++) {
    for (int y = 0; y < 8; y++) {
      if (DIGITS[value][column] & (1 << y)) pixel(frame, x + column, y);
    }
  }
}

static bool write(const char* dir, const char* name, const JsonOut& out) {
  if (!out.ok()) {
    fprintf(stderr, "%s did not fit\n", name);
    return false;
  }
  char path[512];
  snprintf(path, sizeof(path), "%s/%s", dir, name);
  FILE* file = fopen(path, "w");
  if (!file) {
    fprintf(stderr, "cannot write %s\n", path);
    return false;
  }
  fprintf(file, "%s\n", out.json());
  fclose(file);
  return true;
}

struct Net {
  const char* ssid;
  int rssi;
  bool lock;
};

static const Net NETS[] = { { "Home", -58, true }, { "Home-5G", -66, true }, { "Cafe", -80, false } };

static bool netAt(void*, uint8_t place, WifiNetView* net) {
  net->ssid = NETS[place].ssid;
  net->rssi = NETS[place].rssi;
  net->lock = NETS[place].lock;
  return true;
}

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: web_mock <folder>\n");
    return 2;
  }
  const char* dir = argv[1];
  static char buffer[2048];
  bool ok = true;

  // The same places as the clock draws them (src/Display.cpp): digits at 1, 7, 18 and 25, the colon at 14
  StateView state = {};
  state.version = "v2.1.0";
  state.board = "esp32dev";
  state.upSeconds = 86400;
  state.freeHeap = 182340;
  state.live = false;  // the mock server turns the WebSocket away, so the page polls
  state.utc1970 = 1765101600;
  state.offsetSeconds = 19800;
  state.source = TIME_FROM_GPS;
  state.agoSeconds = 3;
  state.is24Hour = true;
  state.gpsData = true;
  state.satsSeen = 11;
  state.satsUsed = 4;
  state.gpsFix = true;
  state.hasAlarm = true;
  state.alarmHour = 6;
  state.alarmMinute = 30;
  state.alarmDays = 1;
  state.ring = RING_IDLE;
  state.message = nullptr;  // no message showing
  state.wifi = F("online");
  state.rssi = -61;
  state.ip = "192.168.1.23";
  state.host = "gps-clock-1a2b";
  state.brightness = 10;
  digit(state.frame, 1, 1);
  digit(state.frame, 7, 5);
  digit(state.frame, 18, 3);
  digit(state.frame, 25, 0);
  for (int y = 3; y <= 4; y++) {
    pixel(state.frame, 14, y);
    pixel(state.frame, 15, y);
  }
  JsonOut stateOut(buffer, sizeof(buffer));
  writeStateJson(stateOut, state);
  ok &= write(dir, "state.json", stateOut);

  Settings settings;
  settingsDefaults(&settings);
  strcpy(settings.zoneName, "Asia/Kolkata");
  strcpy(settings.zoneRule, "IST-5:30");
  strcpy(settings.welcomeText, "Arduino 32x8 GPS Clock");
  strcpy(settings.wifiName, "Home");
  strcpy(settings.wifiPassword, "never-sent");
  settings.latitude = 17.385f;
  settings.longitude = 78.4867f;
  JsonOut settingsOut(buffer, sizeof(buffer));
  writeSettingsJson(settingsOut, settings, true, CpuSpeeds{ 240, 240 });  // an ESP32-S3
  ok &= write(dir, "settings.json", settingsOut);

  WifiView wifi = { "Home", F("online"), "192.168.1.23", "gps-clock-1a2b", -61, SCAN_DONE, 3, netAt, nullptr };
  JsonOut wifiOut(buffer, sizeof(buffer));
  writeWifiJson(wifiOut, wifi);
  ok &= write(dir, "wifi.json", wifiOut);

  // Two alarms, the second one switched off
  const AlarmSetting alarms[] = { { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND | ALARM_OFF } };
  JsonOut alarmsOut(buffer, sizeof(buffer));
  writeAlarmsJson(alarmsOut, alarms, 2, 1234567890UL);
  ok &= write(dir, "alarms.json", alarmsOut);

  // One of each repeat
  const Reminder reminders[] = {
    { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" },
    { MONTHLY, 0, 1, 0, 10, 0, 0, "PAY THE RENT" },
    { ONCE, 2027, 15, 3, 16, 30, 0, "DENTIST AT 5" },
    { MONDAY | THURSDAY, 0, 0, 0, 18, 0, 0, "GYM" },
  };
  JsonOut remindersOut(buffer, sizeof(buffer));
  writeRemindersJson(remindersOut, reminders, 4, 987654321UL);
  ok &= write(dir, "reminders.json", remindersOut);

  JsonOut sessionOut(buffer, sizeof(buffer));
  sessionOut.beginObject();
  sessionOut.boolean(F("in"), false);
  sessionOut.endObject();
  ok &= write(dir, "session.json", sessionOut);

  // An ESP32-S3 with PSRAM and a temperature sensor, so every row of the page has a value.
  SystemView system = {};
  system.chip = "ESP32-S3";
  system.revision = 2;  // v0.2
  system.cores = 2;
  system.cpuMhz = 240;
  system.temperature = 41.5f;
  system.flashSize = 4194304;
  system.flashMhz = 80;
  system.psramSize = 2097152;
  system.psramFree = 2090000;
  system.heapSize = 327680;
  system.freeHeap = 182340;
  system.heapMin = 150000;
  system.heapBlock = 110000;
  system.stackSize = 8192;
  system.stackMin = 5376;
  system.appSize = 1142228;
  system.appSlot = 2031616;
  system.slot = "app0";
  system.updateMax = 2031616;
  system.sdk = "v5.5.1";
  system.core = "3.3.0";
  const uint8_t mac[6] = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF };
  memcpy(system.mac, mac, sizeof(mac));
  system.reset = RESET_POWER_ON;
  system.gpsBaud = 9600;
  system.gpsChars = 123456;
  system.gpsGood = 1000;
  system.gpsBad = 2;
  system.light = 512;
  system.lightMax = 1023;  // ldrRead() reads 10 bits on every board (board.h)
  JsonOut systemOut(buffer, sizeof(buffer));
  writeSystemJson(systemOut, system);
  ok &= write(dir, "system.json", systemOut);

  // The esp32dev env's own pins (platformio.ini and the board's SPI pins), with the
  // matrix CS moved from GPIO 5 to GPIO 4 on the Hardware screen
  static const int8_t board[PIN_ROLES] = { 23, 18, 5, 16, 27, 25, 34 };
  static const int8_t inUse[PIN_ROLES] = { 23, 18, 4, 16, 27, 25, 34 };
  PinsView pins = { CHIP_ESP32, inUse, board, false, 4 };
  JsonOut pinsOut(buffer, sizeof(buffer));
  writePinsJson(pinsOut, pins);
  ok &= write(dir, "pins.json", pinsOut);

  // A D1 mini with its own pins: DIN, CLK and the light sensor have one pin each
  static const int8_t d1[PIN_ROLES] = { 13, 14, 15, 4, 0, 5, 17 };  // 17 is A0
  PinsView d1Pins = { CHIP_ESP8266, d1, d1, false, 4 };
  JsonOut d1Out(buffer, sizeof(buffer));
  writePinsJson(d1Out, d1Pins);
  ok &= write(dir, "pins-d1_mini.json", d1Out);

  // Home Assistant: never set up, online, and waiting after a failure
  Settings ha;
  settingsDefaults(&ha);
  HaView haView = { &ha, HA_STATE_OFF, 0, nullptr, "1a2b" };
  JsonOut haOut(buffer, sizeof(buffer));
  writeHaJson(haOut, haView);
  ok &= write(dir, "ha.json", haOut);

  ha.haOn = 1;
  strcpy(ha.haHost, "192.168.1.20");
  strcpy(ha.haUser, "clock");
  strcpy(ha.haPassword, "never-sent");
  haView.state = HA_STATE_ONLINE;
  JsonOut haOnlineOut(buffer, sizeof(buffer));
  writeHaJson(haOnlineOut, haView);
  ok &= write(dir, "ha-online.json", haOnlineOut);

  haView.state = HA_STATE_WAITING;
  haView.retrySeconds = 45;
  haView.error = F("The broker did not answer.");
  JsonOut haWaitingOut(buffer, sizeof(buffer));
  writeHaJson(haWaitingOut, haView);
  ok &= write(dir, "ha-waiting.json", haWaitingOut);

  // The settings while Home Assistant is on: power saving cannot be turned on
  settings.haOn = 1;
  strcpy(settings.haHost, "192.168.1.20");
  JsonOut settingsHaOut(buffer, sizeof(buffer));
  writeSettingsJson(settingsHaOut, settings, true, CpuSpeeds{ 240, 240 });
  ok &= write(dir, "settings-ha.json", settingsHaOut);
  // The page has one limit for all the texts it scrolls, and one for the Home Assistant boxes
  static_assert(WELCOME_TEXT_SIZE == REMINDER_TEXT_SIZE, "the page has one text limit");
  static_assert(HA_HOST_SIZE == HA_LOGIN_SIZE, "the page has one limit for the broker, the user and the password");
  JsonOut limitsOut(buffer, sizeof(buffer));
  limitsOut.beginObject();
  limitsOut.number(F("textMax"), REMINDER_TEXT_SIZE - 1);
  limitsOut.number(F("brightnessMax"), BRIGHTNESS_MAX);
  limitsOut.number(F("firstYear"), FIRST_YEAR);
  limitsOut.number(F("lastYear"), LAST_YEAR);
  limitsOut.number(F("countdownMax"), COUNTDOWN_MAX_DAYS);
  limitsOut.number(F("pinDigits"), ACCESS_PIN_DIGITS);
  limitsOut.number(F("wifiNameMax"), WIFI_NAME_SIZE - 1);
  limitsOut.number(F("wifiPasswordMax"), WIFI_PASSWORD_SIZE - 1);
  limitsOut.number(F("haTextMax"), HA_HOST_SIZE - 1);
  limitsOut.number(F("haPort"), HA_DEFAULT_PORT);
  limitsOut.endObject();
  ok &= write(dir, "limits.json", limitsOut);

  return ok ? 0 : 1;
}
