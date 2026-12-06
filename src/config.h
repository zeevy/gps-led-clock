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

// The date, moon phase and satellite count scroll this often (2 minutes 30 seconds)
#define DATE_DISPLAY_INTERVAL_MS  (2 * 60 * 1000UL + 30 * 1000UL)

// Text on the LED matrix. Capital letters are easier to read on 8 rows of LEDs.
#define WELCOME_MESSAGE      "Arduino 32x8 GPS Clock"      // Scrolls once at start up
#define NO_GPS_DATA_MESSAGE  "NO GPS DATA - CHECK WIRING"  // Scrolls again and again while the GPS sends nothing

// ============================================================================
// GPS TIMING
// ============================================================================

#define GPS_TIME_MAX_AGE_MS      30000UL  // GPS time older than this is not shown. The waiting screen shows instead.
#define GPS_NO_DATA_TIMEOUT_MS   3000UL   // No good GPS sentence for this long means the GPS sends nothing
#define SATS_IN_VIEW_MAX_AGE_MS  5000UL   // Satellite counts older than this are ignored
#define MIN_VALID_GPS_YEAR       2024     // Earlier dates mean the GPS has no time yet (it sends empty fields, read as 2000)

// ============================================================================
// DEBUG
// ============================================================================

// Prints the GPS status, the time and every scrolled text on the serial monitor (115200 baud).
// Set it to false to save RAM and flash.
#define ENABLE_SERIAL_DEBUG     true
#define GPS_STATUS_INTERVAL_MS  5000UL  // How often the GPS status line is printed

#endif // CONFIG_H
