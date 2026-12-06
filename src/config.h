/**
 * @file config.h
 * @brief Settings for the GPS clock. Change the values here, not in main.cpp.
 *
 * The pins are in board.h, one block per board. Change them with a build
 * flag, for example: PLATFORMIO_BUILD_FLAGS="-D PIN_GPS_RX=4" pio run -t upload
 *
 * @author zeevy
 * @license MIT
 */

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// TIME ZONE
// ============================================================================
//
// Your offset from UTC. West of UTC, make both values negative.
// Examples: India +5:30 is 5, 30. New York -5:00 is -5, 0. Newfoundland -3:30 is -3, -30.
// There is no daylight saving switch. Change the values by hand when it starts or ends.

#define TIMEZONE_OFFSET_HOURS    5
#define TIMEZONE_OFFSET_MINUTES  30

// ============================================================================
// BRIGHTNESS
// ============================================================================

#define LED_BRIGHTNESS_HIGH  10  // Day brightness, 0 to 15
#define LED_BRIGHTNESS_LOW   5   // Night brightness, 0 to 15
#define NIGHT_START_HOUR     21  // Low brightness from 21:00...
#define NIGHT_END_HOUR       7   // ...until 06:59. High brightness again from 07:00.

// ============================================================================
// WHAT IS SHOWN
// ============================================================================

// The info scroll comes this often (2 minutes 30 seconds): the date and today's reminders,
// then the moon phase, the satellite count or the countdowns, in turn
#define DATE_DISPLAY_INTERVAL_MS  (2 * 60 * 1000UL + 30 * 1000UL)

// Text on the LED matrix. Capital letters are easier to read on 8 rows of LEDs.
#define WELCOME_MESSAGE      "Arduino 32x8 GPS Clock"      // Scrolls once at start up
#define NO_GPS_DATA_MESSAGE  "NO GPS DATA - CHECK WIRING"  // Scrolls again and again while the GPS sends nothing

// ============================================================================
// ALARMS AND CHIME
// ============================================================================
//
// Up to 4 alarms in local time: { hour, minute, days }. Days are EVERY_DAY,
// MONDAY_TO_FRIDAY, WEEKEND, or days joined with |, for example MONDAY | THURSDAY.
// Remove the // in front of ALARM_LIST to use them. The buzzer and the button
// are in board.h.
// While an alarm rings: a short press snoozes it, a 2 second hold stops it for the day.

// #define ALARM_LIST  { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND }

#define ALARM_SNOOZE_MS       (9 * 60 * 1000UL)  // A snoozed alarm rings again after 9 minutes
#define ALARM_AUTO_STOP_MS    (2 * 60 * 1000UL)  // A ringing alarm stops by itself after 2 minutes, done for the day
#define ALARM_MISSED_MINUTES  15                 // After a power cut, an alarm or reminder up to 15 minutes late still sounds

// A ding dong at the start of each hour, quiet from NIGHT_START_HOUR until NIGHT_END_HOUR
#define ENABLE_HOURLY_CHIME  false

// ============================================================================
// REMINDERS
// ============================================================================
//
// Up to 8 reminders: { repeat, year, day, month, hour, minute, countdown days, "TEXT" }.
// At its time a reminder beeps and scrolls. Then it scrolls with the date until a
// short press of the button clears it, or the day ends.
//   repeat: ONCE (on the date, in that year), YEARLY (on the date every year), MONTHLY
//           (on the day every month), or days like the alarms: EVERY_DAY, MONDAY | THURSDAY.
//           Write 0 for the parts that the repeat does not use.
//   countdown days: for this many days before, "12 DAYS TO CHRISTMAS" takes its turn
//           in the info scroll with the moon and the satellites. 0 for none.
//   text: at most 32 characters: letters, digits and plain punctuation.
// Remove the // in front of REMINDER_LIST to use them. A long list can go over
// several lines: end each line but the last with a backslash.

// #define REMINDER_LIST  { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" }, { MONTHLY, 0, 1, 0, 10, 0, 0, "PAY THE RENT" }

// ============================================================================
// GPS TIMING
// ============================================================================

#define CLOCK_HOLDOVER_MS        (60 * 60 * 1000UL)  // With no GPS time the clock runs on its own for 1 hour, then the waiting screen shows
#define GPS_NO_DATA_TIMEOUT_MS   3000UL   // No good GPS sentence for this long means the GPS sends nothing
#define SATS_IN_VIEW_MAX_AGE_MS  5000UL   // Satellite counts older than this are ignored
#define MIN_VALID_GPS_YEAR       2024     // Earlier dates mean the GPS has no time yet (it sends empty fields, read as 2000)

// ============================================================================
// DEBUG
// ============================================================================

// Prints the GPS status, the time and every scrolled text on the serial monitor (115200 baud).
// Set it to false to save RAM and flash.
//
// It also takes test commands typed in the serial monitor, in local time:
//   t 06:29:50     sets the time, today
//   d 2026-12-07   sets the date
//   g              goes back to the GPS time
// The GPS does not change a test time. A restart also goes back to the GPS time.
#define ENABLE_SERIAL_DEBUG     true
#define GPS_STATUS_INTERVAL_MS  5000UL  // How often the GPS status line is printed

#endif // CONFIG_H
