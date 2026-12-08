/**
 * @file ClockApi.h
 * @brief What the clock gives the other files: the debug line, the wait and the time
 * format, and on the Wi-Fi boards the state for the web UI and Home Assistant and the
 * changes they make. Each function sits in the file that owns its state; ClockApi.cpp has
 * the ones that use several files.
 *
 * @license MIT
 */

#ifndef CLOCK_API_H
#define CLOCK_API_H

#include <Arduino.h>

#include "board.h"

/** @brief Prints a line on the serial monitor when debug is on */
void debugLine(const __FlashStringHelper* text);

/**
 * @brief Waits like delay(), but keeps reading the GPS and runs the alarms, the button
 * and the buzzer. It ends early when a scroll is stopped (stopScroll()).
 */
void waitMs(unsigned long ms);

/** @brief True when the clock shows the 24 hour time */
bool clockIs24Hour();

#if HAS_WIFI
/** @brief Starts the Wi-Fi, the Wi-Fi setup over USB (Improv) and Home Assistant */
void wifiBegin();

/**
 * @brief Runs the Wi-Fi, Improv, Home Assistant, the firmware check and NTP, and saves a
 * settings change a few seconds after the last one
 */
void wifiUpdate(uint32_t nowMs);
#else
// The Nano has no Wi-Fi
inline void wifiBegin() {}
inline void wifiUpdate(uint32_t) {}
#endif

#if HAS_WIFI

#include <Events.h>
#include <HomeAssistant.h>
#include <Reminders.h>
#include <WebJson.h>

/** @brief The settings changed (CHANGED_ bits from WebForm.h, 0 for the network or the PIN): apply and save */
void clockSettingsChanged(uint16_t changed, bool is24Hour);
/** @brief Saves a waiting settings change now, before a restart */
void clockSaveSettingsNow();

/** @brief The clock part of the state: the time, the GPS, the alarm, the brightness and the matrix */
void clockStateView(StateView* view);
/** @brief The clock part of GET /api/system: the GPS counts and the light sensor */
void clockSystemView(SystemView* view);
/** @brief The clock part of GET /api/pins: the matrix modules */
void clockPinsView(PinsView* view);
/** @brief The time from the phone: it lasts until GPS or NTP time comes */
void clockSetPhoneTime(uint32_t utc2000, uint32_t secondStartMs);
/** @brief A new alarm list: carries the state of each unchanged alarm, and saves. ALARM_OFF in days switches an alarm off. */
void clockSetAlarms(const AlarmSetting* list, uint8_t count);
/** @brief A new reminder list: carries the cleared day of each unchanged reminder, and saves */
void clockSetReminders(const Reminder* list, uint8_t count);
/** @brief Beeps and scrolls a message once, or again and again for minutes */
void clockShowMessage(const char* text, uint8_t minutes);
/** @brief Stops the message */
void clockStopMessage();
/**
 * @brief The firmware upload: 0 to 100 draws its progress as a bar, which stays until the
 * restart. -1: the upload failed, and the clock shows again.
 */
void clockFirmwareProgress(int8_t percent);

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

/** @brief Fills the states Home Assistant shows */
void clockHaStates(HaStates* states);
/** @brief Does a command from Home Assistant */
void clockHaCommand(const HaCommand& command);

#endif

#endif // CLOCK_API_H
