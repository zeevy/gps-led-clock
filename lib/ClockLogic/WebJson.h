/**
 * @file WebJson.h
 * @brief The JSON the web UI reads: the state, the settings and the Wi-Fi networks
 * (tested on the PC)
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
