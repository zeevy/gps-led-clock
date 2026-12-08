/**
 * @file HomeAssistant.cpp
 * @brief Home Assistant discovery, commands and the retry wait (see HomeAssistant.h)
 * @license MIT
 */

#include "HomeAssistant.h"

#include <stdio.h>
#include <string.h>

#include "JsonOut.h"
#include "Message.h"
#include "Settings.h"

namespace {

struct EntityInfo {
  const char* platform;
  const char* key;   // in the topics and the unique id
  const char* name;  // Home Assistant puts the device name in front
  const char* icon;
  const char* category;  // nullptr, "config" or "diagnostic"
  bool command;
  bool state;
};

const EntityInfo ENTITIES[HA_ENTITIES] = {
  { "text", "txt", "Scroll text", "mdi:message-text-outline", nullptr, true, true },
  { "number", "day", "Day brightness", "mdi:brightness-7", "config", true, true },
  { "number", "night", "Night brightness", "mdi:brightness-4", "config", true, true },
  { "select", "mode", "Dim by", "mdi:theme-light-dark", "config", true, true },
  { "switch", "chime", "Hourly chime", "mdi:bell-ring-outline", "config", true, true },
  { "button", "stop", "Stop alarm", "mdi:alarm-off", nullptr, true, false },
  { "binary_sensor", "ring", "Alarm ringing", "mdi:alarm-bell", nullptr, false, true },
  { "sensor", "src", "Time source", "mdi:clock-check-outline", "diagnostic", false, true },
  { "sensor", "sats", "Satellites", "mdi:satellite-variant", "diagnostic", false, true },
};

// The web page's order and names. The value is the brightness mode (config.h).
const char* const MODE_NAMES[BRIGHTNESS_MODES] = { "Hours", "Sun", "Light sensor" };  // _HOURS, _SUN, _LDR
const uint8_t MODE_ORDER[BRIGHTNESS_MODES] = { 1, 0, 2 };  // Sun, Hours, Light sensor, as the page shows them

const size_t COMMAND_MAX = 160;  // 32 characters of 3 UTF-8 bytes each, and room

bool fits(int written, size_t size) { return written > 0 && static_cast<size_t>(written) < size; }

// "gps_clock/1a2b/<key><end>"
bool baseTopic(const char* id, const char* key, const char* end, char* topic, size_t size) {
  return fits(snprintf(topic, size, "gps_clock/%s/%s%s", id, key, end), size);
}

// "7", or "7.0" as some tools send it: 0 to 15
bool readBrightness(const char* text, uint8_t* value) {
  if (text[0] < '0' || text[0] > '9') return false;
  uint16_t number = 0;
  const char* c = text;
  for (; *c >= '0' && *c <= '9'; c++) {
    number = number * 10 + (*c - '0');
    if (number > 15) return false;
  }
  if (*c == '.') {
    c++;
    while (*c == '0') c++;
  }
  if (*c != '\0') return false;
  *value = static_cast<uint8_t>(number);
  return true;
}

}  // namespace

bool haDiscoveryTopic(HaEntity entity, const char* id, char* topic, size_t size) {
  if (entity >= HA_ENTITIES) return false;
  const EntityInfo& e = ENTITIES[entity];
  return fits(snprintf(topic, size, "homeassistant/%s/gps_clock_%s/%s/config", e.platform, id, e.key), size);
}

bool haStateTopic(HaEntity entity, const char* id, char* topic, size_t size) {
  if (entity >= HA_ENTITIES || !ENTITIES[entity].state) return false;
  return baseTopic(id, ENTITIES[entity].key, "", topic, size);
}

void haStatusTopic(const char* id, char* topic, size_t size) { baseTopic(id, "status", "", topic, size); }

void haCommandFilter(const char* id, char* topic, size_t size) { baseTopic(id, "+", "/set", topic, size); }

bool haDiscoveryPayload(HaEntity entity, const HaDevice& device, char* payload, size_t size) {
  if (entity >= HA_ENTITIES) return false;
  const EntityInfo& e = ENTITIES[entity];
  char topic[HA_TOPIC_SIZE];
  char text[HA_TOPIC_SIZE];
  JsonOut out(payload, size);
  out.beginObject();
  out.text("name", e.name);
  snprintf(text, sizeof(text), "gps_clock_%s_%s", device.id, e.key);
  out.text("uniq_id", text);
  out.text("ic", e.icon);
  if (e.category) out.text("ent_cat", e.category);
  if (e.state && baseTopic(device.id, e.key, "", topic, sizeof(topic))) out.text("stat_t", topic);
  if (e.command && baseTopic(device.id, e.key, "/set", topic, sizeof(topic))) out.text("cmd_t", topic);
  haStatusTopic(device.id, topic, sizeof(topic));
  out.text("avty_t", topic);

  switch (entity) {
    case HA_TEXT:
      out.number("max", REMINDER_TEXT_SIZE - 1);
      break;
    case HA_DAY:
    case HA_NIGHT:
      out.number("min", 0);
      out.number("max", 15);
      out.text("mode", "slider");
      break;
    case HA_MODE:
      out.beginArray("ops");
      for (uint8_t mode : MODE_ORDER) out.text(nullptr, MODE_NAMES[mode]);
      out.endArray();
      break;
    case HA_SATS:
      out.text("stat_cla", "measurement");
      break;
    default:
      break;
  }

  out.beginObject("dev");
  snprintf(text, sizeof(text), "gps_clock_%s", device.id);
  out.text("ids", text);
  out.text("name", "GPS Clock");
  if (entity == HA_TEXT) {
    // The whole device block once. The other messages name the device by its id.
    out.text("mf", "gps-led-clock");
    out.text("mdl", "32x8 LED GPS clock");
    if (device.board) out.text("hw", device.board);
    if (device.version) out.text("sw", device.version);
    if (device.address && fits(snprintf(text, sizeof(text), "http://%s/", device.address), sizeof(text))) {
      out.text("cu", text);
    }
  }
  out.endObject();
  out.beginObject("o");
  out.text("name", "gps-led-clock");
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
  if (length >= COMMAND_MAX) return command;
  char text[COMMAND_MAX];
  memcpy(text, payload, length);
  text[length] = '\0';

  if (strcmp(topic, HA_BIRTH_TOPIC) == 0) {
    if (strcmp(text, "online") == 0) command.kind = HA_COMMAND_BIRTH;
    return command;
  }

  // "gps_clock/<id>/<key>/set"
  char prefix[HA_TOPIC_SIZE];
  if (!baseTopic(id, "", "", prefix, sizeof(prefix))) return command;
  size_t prefixLength = strlen(prefix);
  if (strncmp(topic, prefix, prefixLength) != 0) return command;
  const char* key = topic + prefixLength;
  const char* end = strchr(key, '/');
  if (!end || strcmp(end, "/set") != 0) return command;
  size_t keyLength = end - key;

  uint8_t entity = 0;
  while (entity < HA_ENTITIES && !(ENTITIES[entity].command && strlen(ENTITIES[entity].key) == keyLength &&
                                   strncmp(ENTITIES[entity].key, key, keyLength) == 0)) {
    entity++;
  }

  switch (entity) {
    case HA_TEXT: {
      size_t cleaned = fontSafeText(command.text, sizeof(command.text), text);
      if (cleaned >= 1 && cleaned <= REMINDER_TEXT_SIZE - 1) command.kind = HA_COMMAND_TEXT;
      break;
    }
    case HA_DAY:
    case HA_NIGHT:
      if (readBrightness(text, &command.value)) command.kind = entity == HA_DAY ? HA_COMMAND_DAY : HA_COMMAND_NIGHT;
      break;
    case HA_MODE:
      for (uint8_t mode = 0; mode < BRIGHTNESS_MODES; mode++) {
        if (strcmp(text, MODE_NAMES[mode]) == 0) {
          command.kind = HA_COMMAND_MODE;
          command.value = mode;
        }
      }
      break;
    case HA_CHIME:
      if (strcmp(text, "ON") == 0 || strcmp(text, "OFF") == 0) {
        command.kind = HA_COMMAND_CHIME;
        command.value = text[1] == 'N' ? 1 : 0;
      }
      break;
    case HA_STOP:
      if (strcmp(text, "PRESS") == 0) command.kind = HA_COMMAND_STOP;
      break;
    default:
      break;
  }
  if (command.kind != HA_COMMAND_TEXT) command.text[0] = '\0';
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
