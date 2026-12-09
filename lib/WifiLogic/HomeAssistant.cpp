/**
 * @file HomeAssistant.cpp
 * @brief Home Assistant discovery, commands and the retry wait (see HomeAssistant.h)
 * @license MIT
 */

#include "HomeAssistant.h"

#include <stdio.h>
#include <string.h>

#include "FlashTables.h"
#include "JsonOut.h"
#include "Settings.h"

namespace {

// The texts of one entity, in fixed sizes so the table can stay in flash on the D1 mini
struct EntityInfo {
  char platform[14];
  char key[6];    // in the topics and the unique id
  char name[17];  // Home Assistant puts the device name in front
  char icon[25];
  char category[11];  // "", "config" or "diagnostic"
  bool command;
  bool state;
};

// The table is read only here: the D1 mini can read it only as a copy
EntityInfo entityInfo(uint8_t entity) {
  static const EntityInfo ENTITIES[HA_ENTITIES] IN_FLASH = {
    { "text", "txt", "Scroll text", "mdi:message-text-outline", "", true, true },
    { "number", "day", "Day brightness", "mdi:brightness-7", "config", true, true },
    { "number", "night", "Night brightness", "mdi:brightness-4", "config", true, true },
    { "select", "mode", "Dim by", "mdi:theme-light-dark", "config", true, true },
    { "switch", "chime", "Hourly chime", "mdi:bell-ring-outline", "config", true, true },
    { "button", "stop", "Stop alarm", "mdi:alarm-off", "", true, false },
    { "binary_sensor", "ring", "Alarm ringing", "mdi:alarm-bell", "", false, true },
    { "sensor", "src", "Time source", "mdi:clock-check-outline", "diagnostic", false, true },
    { "sensor", "sats", "Satellites", "mdi:satellite-variant", "diagnostic", false, true },
  };
  EntityInfo info;
  copyFromFlash(&info, &ENTITIES[entity], sizeof(info));
  return info;
}

// The web page's order and names. The value is the brightness mode (config.h).
const char* const MODE_NAMES[BRIGHTNESS_MODES] = { "Hours", "Sun", "Light sensor" };  // _HOURS, _SUN, _LDR
const uint8_t MODE_ORDER[BRIGHTNESS_MODES] = { 1, 0, 2 };  // Sun, Hours, Light sensor, as the page shows them

bool fits(int written, size_t size) { return written > 0 && static_cast<size_t>(written) < size; }

// "gps_clock/1a2b/<key><end>"
bool baseTopic(const char* id, const char* key, const char* end, char* topic, size_t size) {
  return fits(formatText(topic, size, "gps_clock/%s/%s%s", id, key, end), size);
}

// "7.0" or "7." as some tools send a whole number becomes "7". Any other text stays as it is.
void dropZeroDecimals(char* text) {
  char* dot = strchr(text, '.');
  if (!dot || dot == text) return;
  const char* c = dot + 1;
  while (*c == '0') c++;
  if (*c == '\0') *dot = '\0';
}

// The entity a "gps_clock/<id>/<key>/set" topic is for, or HA_ENTITIES for none
uint8_t commandEntity(const char* topic, const char* id) {
  char prefix[HA_TOPIC_SIZE];
  if (!baseTopic(id, "", "", prefix, sizeof(prefix))) return HA_ENTITIES;
  size_t prefixLength = strlen(prefix);
  if (strncmp(topic, prefix, prefixLength) != 0) return HA_ENTITIES;
  const char* key = topic + prefixLength;
  const char* end = strchr(key, '/');
  if (!end || strcmp(end, "/set") != 0) return HA_ENTITIES;
  size_t keyLength = end - key;

  uint8_t entity = 0;
  for (; entity < HA_ENTITIES; entity++) {
    EntityInfo e = entityInfo(entity);
    if (e.command && strlen(e.key) == keyLength && strncmp(e.key, key, keyLength) == 0) break;
  }
  return entity;
}

// The field of the web settings form (WebForm.h) that takes the value in command->text
void setting(HaCommand* command, const char* field) {
  command->kind = HA_COMMAND_SETTING;
  command->field = field;
}

}  // namespace

bool haDiscoveryTopic(HaEntity entity, const char* id, char* topic, size_t size) {
  if (entity >= HA_ENTITIES) return false;
  EntityInfo e = entityInfo(entity);
  return fits(formatText(topic, size, "homeassistant/%s/gps_clock_%s/%s/config", e.platform, id, e.key), size);
}

bool haStateTopic(HaEntity entity, const char* id, char* topic, size_t size) {
  if (entity >= HA_ENTITIES) return false;
  EntityInfo e = entityInfo(entity);
  return e.state && baseTopic(id, e.key, "", topic, size);
}

void haStatusTopic(const char* id, char* topic, size_t size) { baseTopic(id, "status", "", topic, size); }

void haCommandFilter(const char* id, char* topic, size_t size) { baseTopic(id, "+", "/set", topic, size); }

bool haDiscoveryPayload(HaEntity entity, const HaDevice& device, char* payload, size_t size) {
  if (entity >= HA_ENTITIES) return false;
  EntityInfo e = entityInfo(entity);
  char topic[HA_TOPIC_SIZE];
  char text[HA_TOPIC_SIZE];
  JsonOut out(payload, size);
  out.beginObject();
  out.text(F("name"), e.name);
  formatText(text, sizeof(text), "gps_clock_%s_%s", device.id, e.key);
  out.text(F("uniq_id"), text);
  out.text(F("ic"), e.icon);
  if (e.category[0]) out.text(F("ent_cat"), e.category);
  if (e.state && baseTopic(device.id, e.key, "", topic, sizeof(topic))) out.text(F("stat_t"), topic);
  if (e.command && baseTopic(device.id, e.key, "/set", topic, sizeof(topic))) out.text(F("cmd_t"), topic);
  haStatusTopic(device.id, topic, sizeof(topic));
  out.text(F("avty_t"), topic);

  switch (entity) {
    case HA_TEXT:
      out.number(F("max"), REMINDER_TEXT_SIZE - 1);
      break;
    case HA_DAY:
    case HA_NIGHT:
      out.number(F("min"), 0);
      out.number(F("max"), BRIGHTNESS_MAX);
      out.text(F("mode"), F("slider"));
      break;
    case HA_MODE:
      out.beginArray(F("ops"));
      for (uint8_t mode : MODE_ORDER) out.text(nullptr, MODE_NAMES[mode]);
      out.endArray();
      break;
    case HA_SATS:
      out.text(F("stat_cla"), F("measurement"));
      break;
    default:
      break;
  }

  out.beginObject(F("dev"));
  formatText(text, sizeof(text), "gps_clock_%s", device.id);
  out.text(F("ids"), text);
  out.text(F("name"), F("GPS Clock"));
  if (entity == HA_TEXT) {
    // The whole device block once. The other messages name the device by its id.
    out.text(F("mf"), device.name);
    out.text(F("mdl"), F("32x8 LED GPS clock"));
    if (device.board) out.text(F("hw"), device.board);
    if (device.version) out.text(F("sw"), device.version);
    if (device.address && fits(formatText(text, sizeof(text), "http://%s/", device.address), sizeof(text))) {
      out.text(F("cu"), text);
    }
  }
  out.endObject();
  out.beginObject(F("o"));
  out.text(F("name"), device.name);
  out.endObject();
  out.endObject();
  return out.ok();
}

const char* haModeName(uint8_t brightnessMode) {
  return brightnessMode < BRIGHTNESS_MODES ? MODE_NAMES[brightnessMode] : MODE_NAMES[1];
}

const char* haSourceName(uint8_t source) {
  static const char* const NAMES[] = { "None", "GPS", "NTP", "Phone", "Test" };  // TimeSource order
  return source < sizeof(NAMES) / sizeof(NAMES[0]) ? NAMES[source] : NAMES[0];
}

HaCommand haCommand(const char* topic, const uint8_t* payload, size_t length, const char* id) {
  HaCommand command;
  if (length >= HA_COMMAND_SIZE) return command;
  char* text = command.text;
  memcpy(text, payload, length);
  text[length] = '\0';

  if (strcmp(topic, HA_BIRTH_TOPIC) == 0 && strcmp(text, "online") == 0) command.kind = HA_COMMAND_BIRTH;

  uint8_t entity = commandEntity(topic, id);
  switch (entity) {
    case HA_TEXT:
      command.kind = HA_COMMAND_TEXT;
      break;
    case HA_DAY:
    case HA_NIGHT:
      dropZeroDecimals(text);
      setting(&command, entity == HA_DAY ? "dayBri" : "nightBri");
      break;
    case HA_MODE: {
      uint8_t mode = 0;
      while (mode < BRIGHTNESS_MODES && strcmp(text, MODE_NAMES[mode]) != 0) mode++;
      if (mode < BRIGHTNESS_MODES) {
        strcpy(text, brightnessModeKey(mode));
        setting(&command, "briMode");
      }
      break;
    }
    case HA_CHIME:
      if (strcmp(text, "ON") == 0 || strcmp(text, "OFF") == 0) {
        strcpy(text, text[1] == 'N' ? "1" : "0");
        setting(&command, "chime");
      }
      break;
    case HA_STOP:
      if (strcmp(text, "PRESS") == 0) command.kind = HA_COMMAND_STOP;
      break;
    default:
      break;
  }
  if (command.kind != HA_COMMAND_TEXT && command.kind != HA_COMMAND_SETTING) text[0] = '\0';
  return command;
}

void HaRetry::failed(uint32_t nowMs) {
  waiting_ = true;
  sinceMs_ = nowMs;
  waitMs_ = nextMs_;
  nextMs_ = nextMs_ >= HA_RETRY_MAX_MS / 2 ? HA_RETRY_MAX_MS : nextMs_ * 2;
}

uint32_t HaRetry::secondsLeft(uint32_t nowMs) const {
  if (due(nowMs)) return 0;
  return (waitMs_ - (nowMs - sinceMs_) + 999) / 1000;
}

uint8_t HaStateSender::take(const HaStates& now, uint32_t nowMs, HaEntity* out) {
  lastMs_ = nowMs;
  uint8_t count = 0;
  if (all_ || now.day != sent_.day) out[count++] = HA_DAY;
  if (all_ || now.night != sent_.night) out[count++] = HA_NIGHT;
  if (all_ || now.mode != sent_.mode) out[count++] = HA_MODE;
  if (all_ || now.chime != sent_.chime) out[count++] = HA_CHIME;
  if (all_ || now.ringing != sent_.ringing) out[count++] = HA_RINGING;
  if (all_ || now.source != sent_.source) out[count++] = HA_SOURCE;
  if (all_ || strcmp(now.text, sent_.text) != 0) out[count++] = HA_TEXT;
  uint8_t sats = sent_.sats;  // a change held back stays not sent
  if (all_ || (now.sats != sent_.sats && nowMs - satsMs_ >= HA_SATS_EVERY_MS)) {
    out[count++] = HA_SATS;
    satsMs_ = nowMs;
    sats = now.sats;
  }
  sent_ = now;
  sent_.sats = sats;
  all_ = false;
  return count;
}

const char* haStateValue(HaEntity entity, const HaStates& states, char number[4]) {
  switch (entity) {
    case HA_DAY: snprintf(number, 4, "%u", (unsigned)states.day); return number;
    case HA_NIGHT: snprintf(number, 4, "%u", (unsigned)states.night); return number;
    case HA_SATS: snprintf(number, 4, "%u", (unsigned)states.sats); return number;
    case HA_MODE: return haModeName(states.mode);
    case HA_CHIME: return states.chime ? "ON" : "OFF";
    case HA_RINGING: return states.ringing ? "ON" : "OFF";
    case HA_SOURCE: return haSourceName(states.source);
    case HA_TEXT: return states.text;
    default: return "";
  }
}
