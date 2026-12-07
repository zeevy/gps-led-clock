/**
 * @file WebJson.cpp
 * @brief The JSON of the web UI (see WebJson.h)
 *
 * @license MIT
 */

#include "WebJson.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// ----------------------------------------------------------------------------
// JsonOut
// ----------------------------------------------------------------------------

JsonOut::JsonOut(char* buffer, size_t size) : buffer_(buffer), size_(size) {
  if (size_ > 0) buffer_[0] = '\0';
  else overflow_ = true;
}

void JsonOut::put(char c) {
  if (length_ + 1 >= size_) {
    overflow_ = true;
    return;
  }
  buffer_[length_++] = c;
  buffer_[length_] = '\0';
}

void JsonOut::put(const char* text) {
  while (*text) put(*text++);
}

void JsonOut::putEscaped(const char* text) {
  static const char HEX_DIGITS[] = "0123456789abcdef";
  for (; *text; text++) {
    unsigned char c = (unsigned char)*text;
    if (c == '"' || c == '\\') {
      put('\\');
      put((char)c);
    } else if (c < 0x20) {
      put("\\u00");
      put(HEX_DIGITS[c >> 4]);
      put(HEX_DIGITS[c & 0x0F]);
    } else {
      put((char)c);  // UTF-8 bytes as they are
    }
  }
}

void JsonOut::item(const char* name) {
  uint16_t bit = (uint16_t)(1u << depth_);
  if (!(empty_ & bit)) put(',');
  empty_ &= (uint16_t)~bit;
  if (name) {
    put('"');
    putEscaped(name);
    put("\":");
  }
}

void JsonOut::beginObject(const char* name) {
  item(name);
  put('{');
  depth_++;
  empty_ |= (uint16_t)(1u << depth_);
}

void JsonOut::endObject() {
  if (depth_ > 0) depth_--;
  put('}');
}

void JsonOut::beginArray(const char* name) {
  item(name);
  put('[');
  depth_++;
  empty_ |= (uint16_t)(1u << depth_);
}

void JsonOut::endArray() {
  if (depth_ > 0) depth_--;
  put(']');
}

void JsonOut::text(const char* name, const char* value) {
  item(name);
  put('"');
  putEscaped(value ? value : "");
  put('"');
}

void JsonOut::number(const char* name, long value) {
  item(name);
  char digits[24];
  snprintf(digits, sizeof(digits), "%ld", value);
  put(digits);
}

void JsonOut::unsignedNumber(const char* name, unsigned long value) {
  item(name);
  char digits[24];
  snprintf(digits, sizeof(digits), "%lu", value);
  put(digits);
}

void JsonOut::boolean(const char* name, bool value) {
  item(name);
  put(value ? "true" : "false");
}

void JsonOut::null(const char* name) {
  item(name);
  put("null");
}

void JsonOut::decimal(const char* name, float value) {
  if (isnan(value)) {
    null(name);
    return;
  }
  item(name);
  long scaled = lroundf(value * 10000.0f);
  char digits[16];
  unsigned long whole = (unsigned long)(scaled < 0 ? -scaled : scaled);
  int length = snprintf(digits, sizeof(digits), "%s%lu.%04lu", scaled < 0 ? "-" : "", whole / 10000, whole % 10000);
  while (length > 0 && digits[length - 1] == '0') digits[--length] = '\0';  // 17.3850 is 17.385
  if (length > 0 && digits[length - 1] == '.') digits[--length] = '\0';      // 78.0000 is 78
  put(digits);
}

// ----------------------------------------------------------------------------
// The replies
// ----------------------------------------------------------------------------

static const char* sourceName(uint8_t source) {
  static const char* const NAMES[] = { "none", "gps", "ntp", "phone", "test" };
  return source < sizeof(NAMES) / sizeof(NAMES[0]) ? NAMES[source] : "none";
}

static const char* ringName(uint8_t ring) {
  return ring == RING_RINGING ? "ringing" : ring == RING_SNOOZED ? "snoozed" : "idle";
}

void writeStateJson(JsonOut& out, const StateView& view) {
  out.beginObject();
  out.text("ver", view.version);
  out.text("board", view.board);
  out.number("up", (long)view.upSeconds);
  out.number("heap", (long)view.freeHeap);
  out.boolean("live", view.live);
  out.unsignedNumber("utc", (unsigned long)view.utc1970);
  out.number("off", (long)view.offsetSeconds);
  out.text("src", sourceName(view.source));
  out.number("ago", (long)view.agoSeconds);
  out.boolean("h24", view.is24Hour);

  out.beginObject("gps");
  out.boolean("data", view.gpsData);
  out.number("seen", view.satsSeen);
  out.number("used", view.satsUsed);
  out.boolean("fix", view.gpsFix);
  out.endObject();

  if (view.hasAlarm) {
    out.beginObject("alarm");
    out.number("h", view.alarmHour);
    out.number("m", view.alarmMinute);
    out.number("days", view.alarmDays);
    out.endObject();
  } else {
    out.null("alarm");
  }
  out.text("ring", ringName(view.ring));
  if (view.message) {
    out.beginObject("msg");
    out.text("text", view.message);
    out.number("left", view.messageLeft);
    out.endObject();
  } else {
    out.null("msg");
  }
  out.text("wifi", view.wifi);
  out.number("rssi", view.rssi);
  out.text("ip", view.ip);
  out.text("host", view.host);
  out.number("bri", view.brightness);

  static const char HEX_DIGITS[] = "0123456789abcdef";
  char frame[FRAME_BYTES * 2 + 1];
  for (uint8_t i = 0; i < FRAME_BYTES; i++) {
    frame[2 * i] = HEX_DIGITS[view.frame[i] >> 4];
    frame[2 * i + 1] = HEX_DIGITS[view.frame[i] & 0x0F];
  }
  frame[FRAME_BYTES * 2] = '\0';
  out.text("frame", frame);
  out.endObject();
}

static const char* brightnessModeName(uint8_t mode) {
  static const char* const NAMES[] = { "hours", "sun", "ldr" };  // BRIGHTNESS_HOURS, _SUN, _LDR
  return mode < BRIGHTNESS_MODES ? NAMES[mode] : "sun";
}

void writeSettingsJson(JsonOut& out, const Settings& settings, bool is24Hour) {
  out.beginObject();
  out.text("zone", settings.zoneName);
  out.text("rule", settings.zoneRule);
  out.boolean("h24", is24Hour);
  out.number("dayBri", settings.dayBrightness);
  out.number("nightBri", settings.nightBrightness);
  out.text("briMode", brightnessModeName(settings.brightnessMode));
  out.number("nightFrom", settings.nightStartHour);
  out.number("nightTo", settings.nightEndHour);
  out.boolean("chime", settings.hourlyChime != 0);
  out.number("infoEvery", settings.infoEverySeconds);
  out.text("welcome", settings.welcomeText);
  out.boolean("saving", settings.powerSaving != 0);
  out.boolean("ha", settings.haOn != 0);  // power saving stays off while Home Assistant is on
  out.decimal("lat", settings.latitude);
  out.decimal("lon", settings.longitude);
  out.endObject();
}

void writeHaJson(JsonOut& out, const HaView& view) {
  static const char* const STATES[] = { "off", "nowifi", "connecting", "online", "waiting" };  // HaStateView order
  const Settings& settings = *view.settings;
  char device[24];
  snprintf(device, sizeof(device), "gps_clock_%s", view.id);
  out.beginObject();
  out.boolean("on", settings.haOn != 0);
  out.text("host", settings.haHost);
  out.number("port", settings.haPort);
  out.text("user", settings.haUser);
  out.boolean("password", settings.haPassword[0] != '\0');
  out.text("state", view.state < sizeof(STATES) / sizeof(STATES[0]) ? STATES[view.state] : STATES[0]);
  out.number("retry", view.state == HA_STATE_WAITING ? view.retrySeconds : 0);
  out.text("error", view.error ? view.error : "");
  out.text("device", device);
  out.endObject();
}

void writeAlarmsJson(JsonOut& out, const AlarmSetting* alarms, uint8_t count) {
  out.beginObject();
  out.number("max", SETTINGS_MAX_ALARMS);
  out.beginArray("alarms");
  for (uint8_t i = 0; i < count; i++) {
    out.beginObject();
    out.number("h", alarms[i].hour);
    out.number("m", alarms[i].minute);
    out.number("days", alarms[i].days & EVERY_DAY);
    out.boolean("on", !(alarms[i].days & ALARM_OFF));
    out.endObject();
  }
  out.endArray();
  out.endObject();
}

static const char* reminderKindName(uint8_t repeat) {
  switch (repeat) {
    case ONCE: return "once";
    case MONTHLY: return "monthly";
    case YEARLY: return "yearly";
    default: return "days";
  }
}

void writeRemindersJson(JsonOut& out, const Reminder* reminders, uint8_t count) {
  out.beginObject();
  out.number("max", SETTINGS_MAX_REMINDERS);
  out.beginArray("reminders");
  for (uint8_t i = 0; i < count; i++) {
    const Reminder& reminder = reminders[i];
    bool days = reminder.repeat < ONCE;
    out.beginObject();
    out.text("repeat", reminderKindName(reminder.repeat));
    out.number("days", days ? reminder.repeat : 0);
    out.number("year", reminder.repeat == ONCE ? reminder.year : 0);
    out.number("day", days ? 0 : reminder.day);
    out.number("month", reminder.repeat == ONCE || reminder.repeat == YEARLY ? reminder.month : 0);
    out.number("h", reminder.hour);
    out.number("m", reminder.minute);
    out.number("countdown", reminder.countdownDays);
    out.text("text", reminder.text);
    out.endObject();
  }
  out.endArray();
  out.endObject();
}

void writeWifiJson(JsonOut& out, const WifiView& view) {
  static const char* const SCANS[] = { "none", "busy", "done" };
  out.beginObject();
  out.text("ssid", view.ssid);
  out.text("state", view.state);
  out.text("ip", view.ip);
  out.text("host", view.host);
  out.number("rssi", view.rssi);
  out.text("scan", view.scan <= SCAN_DONE ? SCANS[view.scan] : "none");
  out.beginArray("nets");
  for (uint8_t i = 0; i < view.netCount; i++) {
    // As many networks as fit. A name of 32 control characters, each written as
    // \u00XX, makes the longest one: 229 bytes, and then 2 more close the reply.
    if (out.room() < 231) break;
    WifiNetView net;
    if (!view.netAt(view.context, i, &net)) break;
    out.beginObject();
    out.text("ssid", net.ssid);
    out.number("rssi", net.rssi);
    out.boolean("lock", net.lock);
    out.endObject();
  }
  out.endArray();
  out.endObject();
}

static const char* resetName(uint8_t reset) {
  static const char* const NAMES[] = {
    "unknown",  "power on",   "restart",      "panic",          "watchdog",
    "brownout", "deep sleep", "external pin", "reset over USB",
  };
  return reset < sizeof(NAMES) / sizeof(NAMES[0]) ? NAMES[reset] : "unknown";
}

/** A value below 0 is one the board cannot tell */
static void numberOrNull(JsonOut& out, const char* name, long value) {
  if (value < 0) out.null(name);
  else out.number(name, value);
}

void writeSystemJson(JsonOut& out, const SystemView& view) {
  char revision[12] = "";
  if (view.revision != NO_REVISION) {
    snprintf(revision, sizeof(revision), "%u.%u", (unsigned)(view.revision / 100), (unsigned)(view.revision % 100));
  }
  char mac[18];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", view.mac[0], view.mac[1], view.mac[2], view.mac[3],
           view.mac[4], view.mac[5]);

  out.beginObject();
  out.text("chip", view.chip);
  out.text("rev", revision);
  out.number("cores", view.cores);
  out.number("mhz", view.cpuMhz);
  // 1 decimal: the sensor is not more exact than that
  out.decimal("temp", roundf(view.temperature * 10.0f) / 10.0f);  // still NAN, so null, for NAN
  out.unsignedNumber("flash", view.flashSize);
  out.number("flashMhz", view.flashMhz);
  out.unsignedNumber("psram", view.psramSize);
  out.unsignedNumber("psramFree", view.psramFree);
  numberOrNull(out, "heapSize", view.heapSize);
  out.unsignedNumber("heap", view.freeHeap);
  numberOrNull(out, "heapMin", view.heapMin);
  out.unsignedNumber("heapBlock", view.heapBlock);
  out.unsignedNumber("app", view.appSize);
  out.unsignedNumber("appSlot", view.appSlot);
  if (view.slot) out.text("slot", view.slot);
  else out.null("slot");
  out.boolean("trial", view.trial);
  out.boolean("rolledBack", view.rolledBack);
  out.unsignedNumber("updateMax", view.updateMax);
  out.text("sdk", view.sdk);
  out.text("core", view.core);
  out.text("mac", mac);
  out.text("reset", resetName(view.reset));

  out.unsignedNumber("gpsBaud", view.gpsBaud);
  out.unsignedNumber("gpsChars", view.gpsChars);
  out.unsignedNumber("gpsGood", view.gpsGood);
  out.unsignedNumber("gpsBad", view.gpsBad);
  numberOrNull(out, "light", view.light);
  out.number("lightMax", view.lightMax);
  out.endObject();
}

void writePinsJson(JsonOut& out, const PinsView& view) {
  out.beginObject();
  out.boolean("trial", view.trial);
  out.number("modules", view.modules);
  out.beginArray("pins");
  for (uint8_t role = 0; role < PIN_ROLES; role++) {
    out.beginObject();
    out.text("key", pinRoleKey((PinRole)role));
    out.text("name", pinRoleName((PinRole)role));
    out.number("pin", view.inUse[role]);
    out.number("board", view.board[role]);
    int8_t options[PIN_OPTIONS_MAX];
    size_t count = pinOptions(view.chip, (PinRole)role, view.board, options, PIN_OPTIONS_MAX);
    out.beginArray("options");
    for (size_t i = 0; i < count; i++) out.number(nullptr, options[i]);
    out.endArray();
    out.endObject();
  }
  out.endArray();
  out.endObject();
}

uint8_t orderNetworks(const NetworkList& list, uint8_t* order, uint8_t max) {
  uint8_t chosen = 0;
  while (chosen < max) {
    // The strongest network not taken yet whose name is not taken yet
    int best = -1;
    for (uint8_t i = 0; i < list.count; i++) {
      if (!list.named(list.context, i)) continue;
      bool taken = false;
      for (uint8_t j = 0; j < chosen && !taken; j++) {
        taken = order[j] == i || list.sameName(list.context, order[j], i);
      }
      if (taken) continue;
      if (best < 0 || list.rssi(list.context, i) > list.rssi(list.context, (uint8_t)best)) best = i;
    }
    if (best < 0) break;
    order[chosen++] = (uint8_t)best;
  }
  return chosen;
}
