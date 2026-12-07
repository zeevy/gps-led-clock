/**
 * @file HaClient.h
 * @brief Home Assistant over MQTT on the ESP32 boards and the D1 mini
 *
 * The discovery messages, the commands and the retry wait are in
 * lib/ClockLogic/HomeAssistant.h, with PC tests. This file talks to the broker.
 *
 * Nothing here may stop the clock. A plain MQTT connect waits 3 to 5 s when the
 * broker's computer is off, and a name lookup up to 7 s, which loses GPS data and
 * stops the scroll. So the name is looked up in the background, and a background TCP
 * check makes sure the broker answers before the real connect, which then takes one
 * round trip. The connect and its wait for the broker's answer are each capped at
 * 1 s; PubSubClient counts that wait in whole seconds, so a port that takes TCP but
 * does not answer MQTT holds the clock for 1 s on each try. A message is sent only
 * when the TCP buffer has room for all of it, so a send never waits; 10 s with no
 * room drops the broker. On the D1 mini, closing a connection with data still not
 * taken waits up to 0.3 s in the core.
 *
 * @license MIT
 */

#ifndef HA_CLIENT_H
#define HA_CLIENT_H

#include "board.h"

#if HAS_WIFI

#include <HomeAssistant.h>
#include <Settings.h>
#include <WebJson.h>

/** @brief Call once in setup(), after netBegin() */
void haBegin(Settings* settings, const char* hostName);

/** @brief Runs the connection, the commands and the states. Call it often, from waitMs(). */
void haUpdate(uint32_t nowMs, bool online);

/**
 * @brief The web UI saved the Home Assistant settings: drop the connection and try
 * again at once. With no change it only tries at once, and only when not online.
 */
void haSettingsSaved(bool changed);

/** @brief The Home Assistant part of GET /api/ha */
void haFillView(HaView* view);

/** @brief The states Home Assistant shows */
struct HaStates {
  uint8_t day;
  uint8_t night;
  uint8_t mode;     // BRIGHTNESS_HOURS, BRIGHTNESS_SUN or BRIGHTNESS_LDR
  bool chime;
  bool ringing;
  uint8_t source;   // TimeSource
  uint8_t sats;
  char text[REMINDER_TEXT_SIZE];  // the message on the matrix, "" for none
};

// main.cpp gives these
void clockHaStates(HaStates* states);
void clockHaCommand(const HaCommand& command);

#endif

#endif // HA_CLIENT_H
