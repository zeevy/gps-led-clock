/**
 * @file WebJson.h
 * @brief The JSON the web UI reads: the state, the settings, the Wi-Fi networks and
 * the board (tested on the PC)
 *
 * Written by hand into a fixed buffer, with no JSON library. The same writers make the
 * replies the web page's tests use, so the page and the firmware cannot drift apart.
 * docs/web-api.md lists every field.
 *
 * @license MIT
 */

#ifndef WEB_JSON_H
#define WEB_JSON_H

#include <stddef.h>
#include <stdint.h>

#include "Settings.h"

/** @brief Writes JSON into a buffer. ok() is false when it did not fit. */
class JsonOut {
 public:
  JsonOut(char* buffer, size_t size);

  /** @brief { at the top, or "name":{ inside an object, or { inside an array (name nullptr) */
  void beginObject(const char* name = nullptr);
  void endObject();
  void beginArray(const char* name);
  void endArray();

  // A value: "name":value inside an object, or value inside an array (name nullptr)
  void text(const char* name, const char* value);
  void number(const char* name, long value);
  /** @brief For UTC seconds, which pass the top of a 32 bit long in 2038 */
  void unsignedNumber(const char* name, unsigned long value);
  void boolean(const char* name, bool value);
  void null(const char* name);
  /** @brief Up to 4 decimals, trailing zeros dropped, null for NAN */
  void decimal(const char* name, float value);

  bool ok() const { return !overflow_; }
  size_t length() const { return length_; }
  /** @brief Bytes still free, the end of text not counted */
  size_t room() const { return length_ + 1 < size_ ? size_ - length_ - 1 : 0; }
  const char* json() const { return buffer_; }

 private:
  void put(char c);
  void put(const char* text);
  void putEscaped(const char* text);
  void item(const char* name);

  char* buffer_;
  size_t size_;
  size_t length_ = 0;
  bool overflow_ = false;
  uint8_t depth_ = 0;
  uint16_t empty_ = 0xFFFF;  // bit d: nothing written yet at depth d
};

/** @brief Where the time came from, for the web UI */
enum TimeSource : uint8_t { TIME_FROM_NONE, TIME_FROM_GPS, TIME_FROM_NTP, TIME_FROM_PHONE, TIME_FROM_TEST };

/** @brief What a ringing alarm does now */
enum RingView : uint8_t { RING_IDLE, RING_RINGING, RING_SNOOZED };

const uint8_t FRAME_BYTES = 32;  // 32x8 pixels: 8 rows of 4 bytes, the top bit of a row's first byte is its left pixel

/** @brief Everything GET /api/state shows */
struct StateView {
  const char* version;
  const char* board;      // the PlatformIO env name
  uint32_t upSeconds;
  uint32_t freeHeap;
  bool live;              // the board serves the WebSocket at /api/live
  uint32_t utc1970;       // UTC seconds from 1970, 0 while the clock has no time
  int32_t offsetSeconds;  // local time minus UTC now
  uint8_t source;         // TimeSource
  int32_t agoSeconds;     // since the source last set the clock, -1 for none
  bool is24Hour;
  bool gpsData;           // the GPS sends good sentences
  uint8_t satsSeen;
  uint8_t satsUsed;
  bool gpsFix;
  bool hasAlarm;          // the next alarm, local time
  uint8_t alarmHour;
  uint8_t alarmMinute;
  uint8_t alarmDays;      // 0 today, 1 tomorrow, up to 7
  uint8_t ring;           // RingView
  const char* message;    // the message from the web UI that shows or waits to, nullptr for none
  uint16_t messageLeft;   // seconds it still repeats, 0 when it scrolls once
  const char* wifi;       // "off", "joining", "online", "hotspot" or "retrying"
  int rssi;               // dBm, 0 when not online
  const char* ip;         // "" when not online
  const char* host;       // "gps-clock-1a2b"
  uint8_t brightness;     // 0 to 15
  uint8_t frame[FRAME_BYTES];
};

void writeStateJson(JsonOut& out, const StateView& view);

/** @brief GET /api/alarms. An alarm with ALARM_OFF in its days is "on":false. */
void writeAlarmsJson(JsonOut& out, const AlarmSetting* alarms, uint8_t count);

/** @brief GET /api/reminders */
void writeRemindersJson(JsonOut& out, const Reminder* reminders, uint8_t count);

/** @brief GET /api/settings. The Wi-Fi password and the PIN are never in it. */
void writeSettingsJson(JsonOut& out, const Settings& settings, bool is24Hour);

/** @brief Where the clock is with the MQTT broker */
enum HaStateView : uint8_t { HA_STATE_OFF, HA_STATE_NO_WIFI, HA_STATE_CONNECTING, HA_STATE_ONLINE, HA_STATE_WAITING };

/** @brief Everything GET /api/ha shows. Never the password: only whether there is one. */
struct HaView {
  const Settings* settings;
  uint8_t state;          // HaStateView
  uint16_t retrySeconds;  // HA_STATE_WAITING: the next try comes in this many seconds
  const char* error;      // why the last try failed, "" for none
  const char* id;         // "1a2b"
};

/** @brief {"on":true,"host":"192.168.1.20","port":1883,"user":"clock","password":true,"state":"online",...} */
void writeHaJson(JsonOut& out, const HaView& view);

/** @brief One network the scan found */
struct WifiNetView {
  const char* ssid;
  int rssi;
  bool lock;  // needs a password
};

/** @brief Gets the network at a place in the list for writeWifiJson(). false: none there. */
typedef bool (*WifiNetAt)(void* context, uint8_t place, WifiNetView* net);

enum ScanView : uint8_t { SCAN_NONE, SCAN_BUSY, SCAN_DONE };

/** @brief Everything GET /api/wifi shows */
struct WifiView {
  const char* ssid;   // the saved network, "" for none
  const char* state;  // as StateView::wifi
  const char* ip;
  const char* host;
  int rssi;
  uint8_t scan;       // ScanView
  uint8_t netCount;
  WifiNetAt netAt;
  void* context;
};

void writeWifiJson(JsonOut& out, const WifiView& view);

/** @brief Why the chip last started */
enum ResetView : uint8_t {
  RESET_UNKNOWN,
  RESET_POWER_ON,
  RESET_RESTART,     // the firmware restarted it
  RESET_PANIC,       // a crash
  RESET_WATCHDOG,    // any watchdog
  RESET_BROWNOUT,    // the supply dropped too low
  RESET_DEEP_SLEEP,
  RESET_PIN,         // the reset pin
  RESET_USB,         // over USB, as after an upload on the S3, C3 and C6
};

const uint16_t NO_REVISION = 0xFFFF;  // SystemView::revision when the chip does not tell

/** @brief Everything GET /api/system shows. A size the board cannot tell is -1, written as null. */
struct SystemView {
  const char* chip;       // "ESP32-S3", "ESP8266EX"
  uint16_t revision;      // major times 100 plus minor (301 is 3.1), NO_REVISION when not known
  uint8_t cores;
  uint16_t cpuMhz;
  float temperature;      // the chip in C, NAN when it has no sensor
  uint32_t flashSize;     // bytes
  uint16_t flashMhz;
  uint32_t psramSize;     // bytes, 0 for none
  uint32_t psramFree;
  int32_t heapSize;       // bytes of heap in all, -1 when not known
  uint32_t freeHeap;
  int32_t heapMin;        // the least free heap since the start, -1 when not known
  uint32_t heapBlock;     // the biggest free block
  uint32_t appSize;       // bytes of the running firmware
  uint32_t appSlot;       // the most the firmware can be
  const char* slot;       // the app slot it runs from, "app0" or "app1", nullptr on the D1 mini
  bool trial;             // a firmware from the web page is on trial (ESP32, see src/Firmware.h)
  bool rolledBack;        // the last firmware from the web page did not prove itself (ESP32)
  uint32_t updateMax;     // the largest firmware file the web page can send, 0 for none
  const char* sdk;        // the Espressif SDK version
  const char* core;       // the Arduino core version
  uint8_t mac[6];         // the Wi-Fi station MAC
  uint8_t reset;          // ResetView
  uint32_t gpsBaud;
  uint32_t gpsChars;      // characters the GPS sent
  uint32_t gpsGood;       // sentences with a good checksum
  uint32_t gpsBad;        // sentences with a bad checksum
  int16_t light;          // the light sensor reading, -1 when the build has no sensor
  uint16_t lightMax;      // the top of its range
};

/** @brief GET /api/system: the chip, the memory and the GPS counts */
void writeSystemJson(JsonOut& out, const SystemView& view);

/** @brief Everything GET /api/pins shows */
struct PinsView {
  PinChip chip;
  const int8_t* inUse;  // the pins the clock runs with now, in PinRole order
  const int8_t* board;  // the board's own pins, in PinRole order
  bool trial;           // a firmware from the web page is on trial: the pins cannot change now
  uint8_t modules;      // 8x8 matrix modules
};

/** @brief GET /api/pins: each pin in use, the board's own pin and the pins it may move to */
void writePinsJson(JsonOut& out, const PinsView& view);

/** @brief The networks of a scan, read through the caller's functions */
struct NetworkList {
  uint8_t count;
  int (*rssi)(void* context, uint8_t index);
  bool (*named)(void* context, uint8_t index);  // false for a hidden network
  bool (*sameName)(void* context, uint8_t a, uint8_t b);
  void* context;
};

const uint8_t WIFI_NETS_MAX = 20;

/**
 * @brief The order to show a scan in: strongest first, each name once (its strongest),
 * no hidden networks, at most max
 * @return how many indexes it wrote to order
 */
uint8_t orderNetworks(const NetworkList& list, uint8_t* order, uint8_t max);

#endif // WEB_JSON_H
