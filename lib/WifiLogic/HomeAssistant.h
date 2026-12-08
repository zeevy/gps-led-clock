/**
 * @file HomeAssistant.h
 * @brief Home Assistant over MQTT: the discovery messages, the commands Home Assistant
 * sends, the state texts and the wait between tries (tested on the PC)
 *
 * Home Assistant finds the clock by MQTT discovery, one message per entity. Each
 * message with its topic fits HA_BUFFER_SIZE, so the MQTT client needs no bigger
 * buffer. Only the first message has the whole device block; the others name the
 * device by its id, as the Home Assistant docs allow. Discovery is not retained: the
 * clock sends it on each connect, and again when Home Assistant says it is back.
 *
 * Topics, for the clock with the id "1a2b" (the 4 characters of its host name):
 *   homeassistant/<platform>/gps_clock_1a2b/<key>/config   discovery
 *   gps_clock/1a2b/status                                   "online", or "offline" as the last will
 *   gps_clock/1a2b/<key>                                    the state of an entity
 *   gps_clock/1a2b/<key>/set                                a command from Home Assistant
 *
 * @license MIT
 */

#ifndef HOME_ASSISTANT_H
#define HOME_ASSISTANT_H

#include <stddef.h>
#include <stdint.h>

#include "Reminders.h"

const size_t HA_BUFFER_SIZE = 512;  // the MQTT packet buffer: the largest discovery message fits
const size_t HA_TOPIC_SIZE = 64;
const size_t HA_ID_SIZE = 5;        // "1a2b" and the end mark
const uint32_t HA_RETRY_FIRST_MS = 30 * 1000UL;
const uint32_t HA_RETRY_MAX_MS = 5 * 60 * 1000UL;
const char HA_BIRTH_TOPIC[] = "homeassistant/status";

/** @brief The entities, in the order their discovery messages go out */
enum HaEntity : uint8_t {
  HA_TEXT,     // text: scrolls once
  HA_DAY,      // number: day brightness 0 to 15
  HA_NIGHT,    // number: night brightness 0 to 15
  HA_MODE,     // select: what the brightness follows
  HA_CHIME,    // switch: the hourly chime
  HA_STOP,     // button: stops a ringing or snoozed alarm
  HA_RINGING,  // binary sensor: an alarm rings
  HA_SOURCE,   // sensor: where the time comes from
  HA_SATS,     // sensor: satellites seen
  HA_ENTITIES
};

/** @brief What the device block of the first discovery message says */
struct HaDevice {
  const char* id;       // "1a2b"
  const char* version;  // the firmware version
  const char* board;    // the PlatformIO env name
  const char* address;  // the IP address, for the link to the web page; nullptr for none
};

/** @brief "homeassistant/<platform>/gps_clock_<id>/<key>/config". false when it does not fit. */
bool haDiscoveryTopic(HaEntity entity, const char* id, char* topic, size_t size);

/** @brief The discovery JSON of one entity. false when it does not fit. */
bool haDiscoveryPayload(HaEntity entity, const HaDevice& device, char* payload, size_t size);

/** @brief "gps_clock/<id>/<key>". false for the stop button, which has no state. */
bool haStateTopic(HaEntity entity, const char* id, char* topic, size_t size);

/** @brief "gps_clock/<id>/status": "online", and "offline" as the last will */
void haStatusTopic(const char* id, char* topic, size_t size);

/** @brief "gps_clock/<id>/+/set": the one subscription for every command */
void haCommandFilter(const char* id, char* topic, size_t size);

/** @brief "Sun", "Hours" or "Light sensor", as the web page names the brightness modes */
const char* haModeName(uint8_t brightnessMode);

/** @brief "GPS", "NTP", "Phone", "Test" or "None" for a TimeSource (ClockLogic.h) */
const char* haSourceName(uint8_t source);

enum HaCommandKind : uint8_t {
  HA_COMMAND_NONE,   // not for the clock, or a value it refuses
  HA_COMMAND_TEXT,   // text: scroll it once
  HA_COMMAND_DAY,    // value: the day brightness
  HA_COMMAND_NIGHT,  // value: the night brightness
  HA_COMMAND_MODE,   // value: BRIGHTNESS_HOURS, BRIGHTNESS_SUN or BRIGHTNESS_LDR
  HA_COMMAND_CHIME,  // value: 1 on, 0 off
  HA_COMMAND_STOP,   // stop the alarm
  HA_COMMAND_BIRTH,  // Home Assistant is back: send discovery and the states again
};

struct HaCommand {
  uint8_t kind = HA_COMMAND_NONE;  // HaCommandKind
  uint8_t value = 0;
  char text[REMINDER_TEXT_SIZE] = "";  // only what the 5x7 font can show
};

/**
 * @brief Reads a message from the broker
 * @param payload not ended by 0; a long one is refused, not cut
 */
HaCommand haCommand(const char* topic, const uint8_t* payload, size_t length, const char* id);

/**
 * @brief The wait between tries: 30 s after the first failure, then twice as long each
 * time, up to 5 minutes. A success starts again from 30 s.
 */
class HaRetry {
 public:
  void failed(uint32_t nowMs);
  /** @brief Connected, or new settings: try at once, and wait 30 s after the next failure */
  void succeeded() { waiting_ = false; nextMs_ = HA_RETRY_FIRST_MS; }
  bool due(uint32_t nowMs) const { return !waiting_ || nowMs - sinceMs_ >= waitMs_; }
  uint32_t secondsLeft(uint32_t nowMs) const;

 private:
  bool waiting_ = false;
  uint32_t sinceMs_ = 0;
  uint32_t waitMs_ = 0;
  uint32_t nextMs_ = HA_RETRY_FIRST_MS;
};

#endif // HOME_ASSISTANT_H
