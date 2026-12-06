/**
 * @file ClockLogic.h
 * @brief Clock logic that needs no hardware
 *
 * Time digits, date and time maths, date text, the moon phase and picture,
 * night hours and the power cycle counter. This library must not include
 * Arduino.h, so it also builds and runs as unit tests on a PC:
 * pio test -e native
 *
 * Use only printf features that avr-libc has (no %f, no * width). The PC
 * printf has them, so the unit tests cannot catch this; check the display
 * text in Wokwi or on the board.
 *
 * @license MIT
 */

#ifndef CLOCK_LOGIC_H
#define CLOCK_LOGIC_H

#include <stddef.h>
#include <stdint.h>

/**
 * @struct TimeDigits
 * @brief The digits of a time as ASCII characters, for comparing and
 * animating digit changes. A space means "nothing shown yet".
 */
struct TimeDigits {
  uint8_t hourOnes = ' ';
  uint8_t hourTens = ' ';
  uint8_t minOnes = ' ';
  uint8_t minTens = ' ';
  uint8_t secOnes = ' ';
  uint8_t secTens = ' ';
};

/**
 * @struct DateTimeParts
 * @brief A date and time split into its parts
 */
struct DateTimeParts {
  uint16_t year;
  uint8_t month;    // 1 = January
  uint8_t day;      // 1 to 31
  uint8_t hour;     // 0 to 23
  uint8_t minute;
  uint8_t second;
  uint8_t weekday;  // 0 = Sunday
};

/**
 * @brief Ordinal suffix for a day number: "st", "nd", "rd" or "th"
 * (11th, 12th and 13th use "th")
 */
const char* ordinalSuffix(int number);

/**
 * @brief Splits a time into display digits
 * @param hour Hour in 24 hour form (0 to 23)
 * @param is24h false shows 12 hour form: 0 and 12 show as 12, 13 as 01
 */
TimeDigits toDigits(uint8_t hour, uint8_t minute, uint8_t second, bool is24h);

/**
 * @brief Seconds from 2000-01-01 00:00:00 to the given date and time.
 * Works for the years 2000 to 2135.
 */
uint32_t secondsSince2000(uint16_t year, uint8_t month, uint8_t day,
                          uint8_t hour, uint8_t minute, uint8_t second);

/**
 * @brief The date, time and weekday for a count of seconds from
 * 2000-01-01 00:00:00. The opposite of secondsSince2000().
 */
DateTimeParts dateTimeFromSeconds(uint32_t seconds);

/**
 * @brief Power cycle count to store for this boot
 * @param stored Value read from EEPROM. A blank EEPROM (0xFFFFFFFF) or any
 * value above 2 x threshold counts as 0
 */
uint32_t nextBootCount(uint32_t stored, uint32_t threshold);

/**
 * @brief Writes a date like "WED 25th MAR 2026"
 * @param weekday 0 = Sunday; values above 6 show as Saturday
 * @param month 1 = January; values out of 1 to 12 are clamped
 */
void formatDate(char* buf, size_t size, uint8_t weekday, uint8_t day, uint8_t month, uint16_t year);

/**
 * @brief True if the hour is in the night, from nightStart until just
 * before nightEnd. The night may go past midnight, for example 21 to 7.
 */
bool isNightHour(uint8_t hour, uint8_t nightStart, uint8_t nightEnd);

/** Size of the moon picture: 8x8 pixels, one byte per row */
#define MOON_ICON_SIZE 8

/**
 * @brief Where the moon is in its cycle: 0 = new moon, 0.5 = full moon,
 * almost 1 = new moon again. Worked out from the time since a known new
 * moon and the average cycle of 29.53 days, so it is right to within
 * about a day.
 * @param utcSeconds UTC time in seconds from 2000-01-01, see secondsSince2000()
 */
float moonCyclePart(uint32_t utcSeconds);

/** @brief The lit part of the moon in percent, 0 to 100 */
uint8_t moonLitPercent(float cyclePart);

/** @brief Writes the phase name and lit percent, for example "WAXING GIBBOUS 85%" */
void formatMoonPhase(char* buf, size_t size, float cyclePart);

/**
 * @brief Works out the 8x8 moon picture for a point in the moon cycle.
 * While waxing the right side is lit, while waning the left side, as seen
 * from the northern hemisphere. Near new moon, when nothing is lit, the
 * picture is the outline of the moon.
 * @param rows Output, one byte per row; the top bit is the left pixel
 */
void buildMoonIcon(float cyclePart, uint8_t rows[MOON_ICON_SIZE]);

#endif // CLOCK_LOGIC_H
