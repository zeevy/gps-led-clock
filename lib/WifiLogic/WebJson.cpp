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

#include "ClockLogic.h"

// ----------------------------------------------------------------------------
// The replies
// ----------------------------------------------------------------------------

static FlashText sourceName(uint8_t source) {
  switch (source) {
    case TIME_FROM_GPS: return F("gps");
    case TIME_FROM_NTP: return F("ntp");
    case TIME_FROM_PHONE: return F("phone");
    case TIME_FROM_TEST: return F("test");
    default: return F("none");
  }
}

static FlashText ringName(uint8_t ring) {
  return ring == RING_RINGING ? F("ringing") : ring == RING_SNOOZED ? F("snoozed") : F("idle");
}

void writeStateJson(JsonOut& out, const StateView& view) {
  out.beginObject();
  out.text(F("ver"), view.version);
  out.text(F("board"), view.board);
  out.number(F("up"), (long)view.upSeconds);
  out.number(F("heap"), (long)view.freeHeap);
  out.boolean(F("live"), view.live);
  out.unsignedNumber(F("utc"), (unsigned long)view.utc1970);
  out.number(F("off"), (long)view.offsetSeconds);
  out.text(F("src"), sourceName(view.source));
  out.number(F("ago"), (long)view.agoSeconds);
  out.boolean(F("h24"), view.is24Hour);

  out.beginObject(F("gps"));
  out.boolean(F("data"), view.gpsData);
  out.number(F("seen"), view.satsSeen);
  out.number(F("used"), view.satsUsed);
  out.boolean(F("fix"), view.gpsFix);
  out.endObject();

  if (view.hasAlarm) {
    out.beginObject(F("alarm"));
    out.number(F("h"), view.alarmHour);
    out.number(F("m"), view.alarmMinute);
    out.number(F("days"), view.alarmDays);
    out.endObject();
  } else {
    out.null(F("alarm"));
  }
  out.text(F("ring"), ringName(view.ring));
  if (view.message) {
    out.beginObject(F("msg"));
    out.text(F("text"), view.message);
    out.number(F("left"), view.messageLeft);
    out.endObject();
  } else {
    out.null(F("msg"));
  }
  out.text(F("wifi"), view.wifi);
  out.number(F("rssi"), view.rssi);
  out.text(F("ip"), view.ip);
  out.text(F("host"), view.host);
  out.number(F("bri"), view.brightness);

  char frame[FRAME_BYTES * 2 + 1];
  for (uint8_t i = 0; i < FRAME_BYTES; i++) {
    frame[2 * i] = hexDigit(view.frame[i] >> 4);
    frame[2 * i + 1] = hexDigit(view.frame[i]);
  }
  frame[FRAME_BYTES * 2] = '\0';
  out.text(F("frame"), frame);
  out.endObject();
}

void writeSettingsJson(JsonOut& out, const Settings& settings, bool is24Hour, const CpuSpeeds& speeds) {
  out.beginObject();
  out.text(F("zone"), settings.zoneName);
  out.text(F("rule"), settings.zoneRule);
  out.boolean(F("h24"), is24Hour);
  out.number(F("dayBri"), settings.dayBrightness);
  out.number(F("nightBri"), settings.nightBrightness);
  out.text(F("briMode"), brightnessModeKey(settings.brightnessMode));
  out.number(F("nightFrom"), settings.nightStartHour);
  out.number(F("nightTo"), settings.nightEndHour);
  out.boolean(F("chime"), settings.hourlyChime != 0);
  out.number(F("infoEvery"), settings.infoEverySeconds);
  out.text(F("welcome"), settings.welcomeText);
  out.boolean(F("saving"), settings.powerSaving != 0);
  out.number(F("cpu"), settings.cpuMhz);  // 0: the board's own speed
  out.number(F("cpuOwn"), speeds.own);
  out.number(F("cpuTop"), speeds.top);
  out.boolean(F("ha"), settings.haOn != 0);  // power saving stays off while Home Assistant is on
  out.decimal(F("lat"), roundedPosition(settings.latitude));  // a value saved before 2 decimals too
  out.decimal(F("lon"), roundedPosition(settings.longitude));
  out.endObject();
}

static FlashText haStateName(uint8_t state) {
  switch (state) {
    case HA_STATE_NO_WIFI: return F("nowifi");
    case HA_STATE_CONNECTING: return F("connecting");
    case HA_STATE_ONLINE: return F("online");
    case HA_STATE_WAITING: return F("waiting");
    default: return F("off");
  }
}

void writeHaJson(JsonOut& out, const HaView& view) {
  const Settings& settings = *view.settings;
  char device[24];
  formatText(device, sizeof(device), "gps_clock_%s", view.id);
  out.beginObject();
  out.boolean(F("on"), settings.haOn != 0);
  out.text(F("host"), settings.haHost);
  out.number(F("port"), settings.haPort);
  out.text(F("user"), settings.haUser);
  out.boolean(F("password"), settings.haPassword[0] != '\0');
  out.text(F("state"), haStateName(view.state));
  out.number(F("retry"), view.state == HA_STATE_WAITING ? view.retrySeconds : 0);
  out.text(F("error"), view.error);  // nullptr writes ""
  out.text(F("device"), device);
  out.endObject();
}

void writeAlarmsJson(JsonOut& out, const AlarmSetting* alarms, uint8_t count, uint32_t version) {
  out.beginObject();
  out.unsignedNumber(F("version"), version);
  out.number(F("max"), SETTINGS_MAX_ALARMS);
  out.beginArray(F("alarms"));
  for (uint8_t i = 0; i < count; i++) {
    out.beginObject();
    out.number(F("h"), alarms[i].hour);
    out.number(F("m"), alarms[i].minute);
    out.number(F("days"), alarms[i].days & EVERY_DAY);
    out.boolean(F("on"), !(alarms[i].days & ALARM_OFF));
    out.endObject();
  }
  out.endArray();
  out.endObject();
}

void writeRemindersJson(JsonOut& out, const Reminder* reminders, uint8_t count, uint32_t version) {
  out.beginObject();
  out.unsignedNumber(F("version"), version);
  out.number(F("max"), SETTINGS_MAX_REMINDERS);
  out.beginArray(F("reminders"));
  for (uint8_t i = 0; i < count; i++) {
    const Reminder& reminder = reminders[i];
    bool days = reminder.repeat < ONCE;
    out.beginObject();
    out.text(F("repeat"), reminderRepeatKey(reminder.repeat));
    out.number(F("days"), days ? reminder.repeat : 0);
    out.number(F("year"), reminder.repeat == ONCE ? reminder.year : 0);
    out.number(F("day"), days ? 0 : reminder.day);
    out.number(F("month"), reminder.repeat == ONCE || reminder.repeat == YEARLY ? reminder.month : 0);
    out.number(F("h"), reminder.hour);
    out.number(F("m"), reminder.minute);
    out.number(F("countdown"), reminder.countdownDays);
    out.text(F("text"), reminder.text);
    out.endObject();
  }
  out.endArray();
  out.endObject();
}

void writeWifiJson(JsonOut& out, const WifiView& view) {
  out.beginObject();
  out.text(F("ssid"), view.ssid);
  out.text(F("state"), view.state);
  out.text(F("ip"), view.ip);
  out.text(F("host"), view.host);
  out.number(F("rssi"), view.rssi);
  out.text(F("scan"), view.scan == SCAN_BUSY ? F("busy") : view.scan == SCAN_DONE ? F("done") : F("none"));
  out.beginArray(F("nets"));
  for (uint8_t i = 0; i < view.netCount; i++) {
    // As many networks as fit. A name of 32 control characters, each written as
    // \u00XX, makes the longest one: 229 bytes, and then 2 more close the reply.
    if (out.room() < 231) break;
    WifiNetView net;
    if (!view.netAt(view.context, i, &net)) break;
    out.beginObject();
    out.text(F("ssid"), net.ssid);
    out.number(F("rssi"), net.rssi);
    out.boolean(F("lock"), net.lock);
    out.endObject();
  }
  out.endArray();
  out.endObject();
}

static FlashText resetName(uint8_t reset) {
  switch (reset) {
    case RESET_POWER_ON: return F("power on");
    case RESET_RESTART: return F("restart");
    case RESET_PANIC: return F("panic");
    case RESET_WATCHDOG: return F("watchdog");
    case RESET_BROWNOUT: return F("brownout");
    case RESET_DEEP_SLEEP: return F("deep sleep");
    case RESET_PIN: return F("external pin");
    case RESET_USB: return F("reset over USB");
    default: return F("unknown");
  }
}

/** A value below 0 is one the board cannot tell */
static void numberOrNull(JsonOut& out, FlashText name, long value) {
  if (value < 0) out.null(name);
  else out.number(name, value);
}

void writeSystemJson(JsonOut& out, const SystemView& view) {
  char revision[12] = "";
  if (view.revision != NO_REVISION) {
    formatText(revision, sizeof(revision), "%u.%u", (unsigned)(view.revision / 100), (unsigned)(view.revision % 100));
  }
  char mac[18];
  formatText(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", view.mac[0], view.mac[1], view.mac[2], view.mac[3],
           view.mac[4], view.mac[5]);

  out.beginObject();
  out.text(F("chip"), view.chip);
  out.text(F("rev"), revision);
  out.number(F("cores"), view.cores);
  out.number(F("mhz"), view.cpuMhz);
  // 1 decimal: the sensor is not more exact than that
  out.decimal(F("temp"), roundf(view.temperature * 10.0f) / 10.0f);  // still NAN, so null, for NAN
  out.unsignedNumber(F("flash"), view.flashSize);
  out.number(F("flashMhz"), view.flashMhz);
  out.unsignedNumber(F("psram"), view.psramSize);
  out.unsignedNumber(F("psramFree"), view.psramFree);
  numberOrNull(out, F("heapSize"), view.heapSize);
  out.unsignedNumber(F("heap"), view.freeHeap);
  numberOrNull(out, F("heapMin"), view.heapMin);
  out.unsignedNumber(F("heapBlock"), view.heapBlock);
  out.unsignedNumber(F("stackSize"), view.stackSize);
  out.unsignedNumber(F("stackMin"), view.stackMin);
  out.unsignedNumber(F("app"), view.appSize);
  out.unsignedNumber(F("appSlot"), view.appSlot);
  if (view.slot) out.text(F("slot"), view.slot);
  else out.null(F("slot"));
  out.boolean(F("trial"), view.trial);
  out.boolean(F("rolledBack"), view.rolledBack);
  out.boolean(F("saveFailing"), view.saveFailing);
  out.number(F("saveFailures"), view.saveFailures);
  out.unsignedNumber(F("updateMax"), view.updateMax);
  out.text(F("sdk"), view.sdk);
  out.text(F("core"), view.core);
  out.text(F("mac"), mac);
  out.text(F("reset"), resetName(view.reset));

  out.unsignedNumber(F("gpsBaud"), view.gpsBaud);
  out.unsignedNumber(F("gpsChars"), view.gpsChars);
  out.unsignedNumber(F("gpsGood"), view.gpsGood);
  out.unsignedNumber(F("gpsBad"), view.gpsBad);
  numberOrNull(out, F("light"), view.light);
  out.number(F("lightMax"), view.lightMax);
  out.endObject();
}

void writePinsJson(JsonOut& out, const PinsView& view) {
  out.beginObject();
  out.boolean(F("trial"), view.trial);
  out.number(F("modules"), view.modules);
  out.beginArray(F("pins"));
  for (uint8_t role = 0; role < PIN_ROLES; role++) {
    out.beginObject();
    out.text(F("key"), pinRoleKey((PinRole)role));
    out.text(F("name"), pinRoleName((PinRole)role));
    out.number(F("pin"), view.inUse[role]);
    out.number(F("board"), view.board[role]);
    int8_t options[PIN_OPTIONS_MAX];
    size_t count = pinOptions(view.chip, (PinRole)role, view.board, options, PIN_OPTIONS_MAX);
    out.beginArray(F("options"));
    for (size_t i = 0; i < count; i++) out.number(nullptr, options[i]);
    out.endArray();
    out.endObject();
  }
  out.endArray();
  out.endObject();
}
