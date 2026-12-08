/**
 * @file config.h
 * @brief Settings for the GPS clock. Change the values here, not in main.cpp.
 *
 * The pins are in board.h, one block per board. Change them with a build
 * flag, for example: PLATFORMIO_BUILD_FLAGS="-D PIN_GPS_RX=4" pio run -t upload
 * The switches in #ifndef can be set the same way.
 *
 * The Wi-Fi boards set the time zone, the brightness and night hours, the chime,
 * the info scroll, the welcome text and power saving on their web page. The values
 * here are only the first ones. Once saved on the clock, a new upload keeps them.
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
// The Nano: your offset from UTC. West of UTC, make both values negative.
// Examples: India +5:30 is 5, 30. New York -5:00 is -5, 0. Newfoundland -3:30 is -3, -30.
// There is no daylight saving switch. Change the values by hand when it starts or ends.

#define TIMEZONE_OFFSET_HOURS    5
#define TIMEZONE_OFFSET_MINUTES  30

// The Wi-Fi boards (ESP32, D1 mini): a time zone rule, which also switches daylight
// saving on and off by itself. Find the rule for your city in the list at
// https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
// Examples:
//   India              "IST-5:30"
//   Australia/Sydney   "AEST-10AEDT,M10.1.0,M4.1.0/3"
//   Europe/London      "GMT0BST,M3.5.0/1,M10.5.0"
//   America/New_York   "EST5EDT,M3.2.0,M11.1.0"
// The sign is the other way round from the usual one: India, east of UTC, is -5:30.

#define TIME_ZONE  "IST-5:30"

// ============================================================================
// BRIGHTNESS
// ============================================================================

//
// BRIGHTNESS_MODE picks how the brightness changes:
//   BRIGHTNESS_SUN    low from sunset to sunrise. Until the GPS has had a position fix
//                     once, it works like BRIGHTNESS_HOURS. The default, but not on the
//                     Nano: see ENABLE_SUN_TIMES.
//   BRIGHTNESS_HOURS  low from NIGHT_START_HOUR until NIGHT_END_HOUR. The Nano default.
//   BRIGHTNESS_LDR    a light sensor sets it, from LED_BRIGHTNESS_LOW to LED_BRIGHTNESS_HIGH.
//                     The sensor is on PIN_LDR (board.h); see the README for the wiring.
// A ringing alarm always shows at LED_BRIGHTNESS_HIGH.

#define BRIGHTNESS_HOURS  0
#define BRIGHTNESS_SUN    1
#define BRIGHTNESS_LDR    2

#ifndef BRIGHTNESS_MODE
#if defined(ARDUINO_ARCH_AVR)
#define BRIGHTNESS_MODE      BRIGHTNESS_HOURS
#else
#define BRIGHTNESS_MODE      BRIGHTNESS_SUN
#endif
#endif
#define LED_BRIGHTNESS_HIGH  10  // Day brightness, 0 to 15
#define LED_BRIGHTNESS_LOW   5   // Night brightness, 0 to 15
#define NIGHT_START_HOUR     21  // Low brightness from 21:00...
#define NIGHT_END_HOUR       7   // ...until 06:59. High brightness again from 07:00.

// Light sensor readings, 0 to 1023. More light gives a higher reading. The serial
// monitor shows the reading when debug is on: note it in a dark room and in daylight.
#define LDR_DARK    100  // At or below this: LED_BRIGHTNESS_LOW
#define LDR_BRIGHT  700  // At or above this: LED_BRIGHTNESS_HIGH

// ============================================================================
// WHAT IS SHOWN
// ============================================================================

// The info scroll comes this often (2 minutes 30 seconds): the date and today's reminders,
// then the moon phase, sunrise and sunset, the satellite count or the countdowns, in turn
#define DATE_DISPLAY_INTERVAL_MS  (2 * 60 * 1000UL + 30 * 1000UL)

// Sunrise and sunset take their turn in the info scroll, for example
// "SUNRISE 06:29 SUNSET 17:52". They need a GPS position fix once; the clock saves
// the position, so after that they also work indoors.
// Off on the Nano: the sun maths takes about 2.6 KB of flash, and with the serial
// debug on there is then no room for alarms and reminders. To use it on the Nano
// with alarms or reminders, set ENABLE_SERIAL_DEBUG to false.
#ifndef ENABLE_SUN_TIMES
#if defined(ARDUINO_ARCH_AVR)
#define ENABLE_SUN_TIMES  false
#else
#define ENABLE_SUN_TIMES  true
#endif
#endif

// Text on the LED matrix. Capital letters are easier to read on 8 rows of LEDs.
#define WELCOME_MESSAGE      "Arduino 32x8 GPS Clock"      // Scrolls once at start up
#define NO_GPS_DATA_MESSAGE  "NO GPS DATA - CHECK WIRING"  // Scrolls again and again while the GPS sends nothing

// ============================================================================
// ALARMS AND CHIME
// ============================================================================
//
// Up to 4 alarms in local time (8 on the Wi-Fi boards): { hour, minute, days }. Days are EVERY_DAY,
// MONDAY_TO_FRIDAY, WEEKEND, or days joined with |, for example MONDAY | THURSDAY.
// Remove the // in front of ALARM_LIST to use them. The buzzer and the button
// are in board.h. On the Wi-Fi boards this is only the first list: the web page sets them after that.
// While an alarm rings: a short press snoozes it, a 2 second hold stops it for the day.

// #define ALARM_LIST  { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND }

#define ALARM_SNOOZE_MS       (9 * 60 * 1000UL)  // A snoozed alarm rings again after 9 minutes
#define ALARM_AUTO_STOP_MS    (2 * 60 * 1000UL)  // A ringing alarm stops by itself after 2 minutes, done for the day
#define ALARM_MISSED_MINUTES  15                 // After a power cut, an alarm or reminder up to 15 minutes late still sounds

// A ding dong at the start of each hour, quiet from NIGHT_START_HOUR until NIGHT_END_HOUR
#ifndef ENABLE_HOURLY_CHIME
#define ENABLE_HOURLY_CHIME  false
#endif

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
// several lines: end each line but the last with a backslash. On the Wi-Fi boards
// this is only the first list: the web page sets them after that.

// #define REMINDER_LIST  { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" }, { MONTHLY, 0, 1, 0, 10, 0, 0, "PAY THE RENT" }

// ============================================================================
// GPS TIMING
// ============================================================================

#define CLOCK_HOLDOVER_MS        (60 * 60 * 1000UL)  // With no GPS time the clock runs on its own for 1 hour, then the waiting screen shows
#define GPS_NO_DATA_TIMEOUT_MS   3000UL   // No good GPS sentence for this long means the GPS sends nothing
#define SATS_IN_VIEW_MAX_AGE_MS  5000UL   // Satellite counts older than this are ignored
#define MIN_VALID_GPS_YEAR       2024     // Earlier dates mean the GPS has no time yet (it sends empty fields, read as 2000)

// ============================================================================
// WI-FI (ESP32 and D1 mini)
// ============================================================================
//
// The first start opens the setup hotspot gps-clock-setup-XXXX. The matrix scrolls its
// name and password. Join it from a phone, pick your Wi-Fi on the page that opens and
// save. With no GPS time, the clock then takes the time from the internet (NTP).

#define NTP_SERVER_1  "pool.ntp.org"
#define NTP_SERVER_2  "time.google.com"

// Power saving keeps the Wi-Fi off. Without GPS time it comes on every 30 minutes to
// get the time from the internet. A 5 or 10 second hold of the button turns it on for
// 10 minutes. The ESP32 boards also run at 80 MHz.
#define ENABLE_POWER_SAVING  false

// ============================================================================
// DEBUG
// ============================================================================

// Prints the GPS status, the time and every scrolled text on the serial monitor (115200 baud).
// Set it to false to save RAM and flash. The ESP32 boards and the D1 mini still open the
// serial port, for the Wi-Fi setup from the install page (Improv).
//
// It also takes test commands typed in the serial monitor, in local time:
//   t 06:29:50     sets the time, today
//   d 2026-12-07   sets the date
//   g              goes back to the GPS time
// The GPS does not change a test time. A restart also goes back to the GPS time.
#ifndef ENABLE_SERIAL_DEBUG
#define ENABLE_SERIAL_DEBUG     true
#endif
#define GPS_STATUS_INTERVAL_MS  5000UL  // How often the GPS status line is printed

#endif // CONFIG_H
