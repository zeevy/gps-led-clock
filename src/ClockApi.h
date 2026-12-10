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
#include "config.h"

/** @brief Prints a line on the serial monitor when debug is on */
void debugLine(const __FlashStringHelper* text);

#if ENABLE_SERIAL_DEBUG && HAS_WIFI
/**
 * @brief The serial log. It keeps each line and sends it in one write at the line end: on
 * the S2 mini each write may wait for the computer (serialBegin() in board.h).
 */
Print& logOut();
#else
/** @brief The serial log */
inline decltype(Serial)& logOut() {
  return Serial;
}
#endif

/**
 * @brief Waits like delay(), but keeps reading the GPS and runs the alarms, the button
 * and the buzzer, and feeds the loop watchdog. It ends early when a scroll is stopped
 * (stopScroll()).
 */
void waitMs(unsigned long ms);

/** @brief True when the clock shows the 24 hour time */
bool clockIs24Hour();

/** @brief An alarm rings now. A firmware upload waits until it is stopped. */
bool alarmRinging();

#if HAS_WIFI
/** @brief Starts the Wi-Fi, the web UI, the Wi-Fi setup over USB (Improv) and Home Assistant */
void wifiBegin();

/**
 * @brief Runs the Wi-Fi, the web UI, Improv, Home Assistant, the firmware check and NTP,
 * and saves a settings change a few seconds after the last one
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
#include <WebForm.h>
#include <WebJson.h>

// The settings belong to the clock. The Wi-Fi files read them through the pointer they
// get at the start, and change them only with these calls.

/**
 * @brief The settings changed (CHANGED_ bits from Settings.h, 0 when only the time format may have): apply and save
 * @param fromHa a change from Home Assistant, saved on the long timer (clockSaveFromHa())
 */
void clockSettingsChanged(uint16_t changed, bool is24Hour, bool fromHa = false);
/** @brief Saves the settings a few seconds after the last change, so a burst of changes writes the flash once */
void clockSaveLater();
/** @brief Saves a change from Home Assistant 30 minutes after the first one that waits (lib/WifiLogic/SaveTimer.h) */
void clockSaveFromHa();
/** @brief Saves a waiting settings change now, before a restart */
void clockSaveSettingsNow();
/** @brief A new web PIN. clockSaveLater() keeps it. */
void clockSetWebPin(uint32_t pin);
/** @brief A new Wi-Fi login, not checked: netSetLogin() checks it. clockSaveLater() keeps it. Not from the settings themselves. */
void clockSetWifiLogin(const char* name, const char* password);
/** @brief New pins, PIN_ROLES values, -1 for the board pin. clockSaveLater() keeps them. */
void clockSetPins(const int8_t* pins);
/**
 * @brief The settings form of the web UI: checked, applied and saved. False with the reason in error.
 * @param fromHa a setting from Home Assistant, saved on the long timer
 */
bool clockSettingsForm(const FormField* fields, uint8_t count, FlashText* error, bool fromHa = false);
/** @brief The Home Assistant form: checked, applied and saved, and a changed broker is tried at once */
bool clockHaForm(const FormField* fields, uint8_t count, FlashText* error);
/** @brief The board's CPU speeds, for the settings reply and form */
CpuSpeeds clockCpuSpeeds();
/** @brief Runs the CPU at the speed the settings give (cpuSpeedToRun()) */
void cpuSpeedFromSettings();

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
/** @brief Stops a chime or beep and turns the buzzer off, before a firmware upload holds the loop */
void clockStopSound();

/** @brief Fills the states Home Assistant shows */
void clockHaStates(HaStates* states);
/** @brief Does a command from Home Assistant */
void clockHaCommand(const HaCommand& command);

#endif

#endif // CLOCK_API_H
