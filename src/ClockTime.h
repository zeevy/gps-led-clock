/**
 * @file ClockTime.h
 * @brief The clock's own time: where it comes from, the local time and the time format
 *
 * @license MIT
 */

#ifndef CLOCK_TIME_H
#define CLOCK_TIME_H

#include <ClockLogic.h>

#include "ClockSetup.h"

#if HAS_WIFI
#include <WebJson.h>
#endif

/** @brief The clock has the time: from the GPS in the last hour, NTP, the phone, or a test time */
bool timeIsValid();

/** @brief A test time from the serial monitor is set, and the GPS does not change it */
bool testTimeOn();

/** @brief The local time of the last updateLocalTime() */
const DateTimeParts& localTimeNow();

/** @brief The UTC time of the last updateLocalTime(), in seconds from 2000 */
uint32_t utcNow();

/** @brief Sets the own clock from the GPS when it brings a new date and time */
void syncClockFromGps();

/** @brief Runs the own clock. Call it often. */
void updateClock(uint32_t nowMs);

#if ENABLE_SERIAL_DEBUG || HAS_WIFI
/** @brief UTC from a local time */
uint32_t utcFromLocal(uint32_t local);
#endif

/** @brief Local time in seconds from 2000-01-01, from the own clock */
uint32_t localSecondsNow();

/** @brief Turns the own clock (UTC) into utcNow() and localTimeNow() */
void updateLocalTime();

/** @brief Sets the time format from the saved one or a setting, with no save */
void useTimeFormat(bool is24Hour);

#if !HAS_WIFI
/** @brief Switches the time format after POWER_CYCLE_THRESHOLD starts in a row were cut short */
void checkPowerCycles();
#endif

#if HAS_WIFI
/** @brief True while the GPS gives the time. Then NTP is stopped. */
bool gpsHasTime();

/** @brief Sets the own clock from NTP, while the GPS gives no time */
void syncClockFromNtp();


/** @brief Where the time comes from, TIME_FROM_NONE without a time */
uint8_t timeSourceNow();

/** @brief The time part of the web UI state */
void timeFillView(StateView* view, uint32_t nowMs);
#endif

#if ENABLE_SERIAL_DEBUG
/** @brief Prints one GPS status line, for example "GPS chars=12127 ok=444 bad=0 sats=0" */
void printGpsStatus();
#endif

#if ENABLE_SERIAL_DEBUG || HAS_WIFI
/** @brief Reads the serial port: the install page's Wi-Fi setup on the Wi-Fi boards, and the test commands */
void readSerial();
#endif

#endif // CLOCK_TIME_H
