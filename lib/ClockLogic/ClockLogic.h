/**
 * @file ClockLogic.h
 * @brief Clock logic that needs no hardware
 *
 * Time digits, date and time maths, the own clock, date text, the moon phase
 * and picture, night hours, the power cycle counter and the serial test
 * commands. Alarms and the chime are in Events.h, reminders in Reminders.h,
 * the button in Button.h, the sounds in Sound.h and the rules in Rules.h.
 *
 * This library must not include Arduino.h, so it also builds and runs as unit
 * tests on a PC: pio test -e native
 *
 * The texts the Nano shows are built with TextWriter (TextWriter.h) and the
 * moon with whole numbers. snprintf and float maths would take about 3 KB of
 * its 30 KB of flash.
 *
 * @license MIT
 */

#ifndef CLOCK_LOGIC_H
#define CLOCK_LOGIC_H

#include <stddef.h>
#include <stdint.h>

#include "ClockLimits.h"

class TextWriter;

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
 * @brief Splits a time into display digits
 * @param hour Hour in 24 hour form (0 to 23)
 * @param is24h false shows 12 hour form: 0 and 12 show as 12, 13 as 01
 */
TimeDigits toDigits(uint8_t hour, uint8_t minute, uint8_t second, bool is24h);

/**
 * @brief Days from 2000-01-01 to a date, 2000-01-01 is day 0.
 * Works for the years 2000 to LAST_YEAR (2135).
 */
uint16_t daysSince2000(uint16_t year, uint8_t month, uint8_t day);

/**
 * @brief Seconds from 2000-01-01 00:00:00 to the given date and time.
 * Works for the years 2000 to LAST_YEAR (2135).
 */
uint32_t secondsSince2000(uint16_t year, uint8_t month, uint8_t day,
                          uint8_t hour, uint8_t minute, uint8_t second);

/**
 * @brief The date, time and weekday for a count of seconds from
 * 2000-01-01 00:00:00. The opposite of secondsSince2000().
 */
DateTimeParts dateTimeFromSeconds(uint32_t seconds);

/** @brief Days in a month (1 = January), 29 for February in a leap year */
uint8_t daysInMonth(uint16_t year, uint8_t month);

/** @brief The weekday of a day counted from 2000-01-01, 0 = Sunday */
uint8_t weekdayOf(uint16_t day);

/**
 * @class OwnClock
 * @brief Keeps the time between syncs: the last synced time plus the
 * milliseconds counted since then.
 *
 * millis() wraps after 49.7 days. update() moves the start point forward in
 * whole seconds each time, so the clock keeps going past that.
 */
class OwnClock {
 public:
  /**
   * @brief Sets the time
   * @param seconds UTC seconds from 2000-01-01, see secondsSince2000()
   * @param nowMs millis() now
   * @param holdMs how long the time stays valid with no new set(). 0 means
   * until the next set()
   */
  void set(uint32_t seconds, uint32_t nowMs, uint32_t holdMs);

  /** @brief Forgets the time until the next set() */
  void clear() { valid_ = false; }

  /**
   * @brief Moves the clock to nowMs. Call it often, at least once a day. A nowMs from
   * before the last set() counts as no time passed.
   * @return true while the time is valid
   */
  bool update(uint32_t nowMs);

  /** @brief UTC seconds from 2000-01-01 at the last update() */
  uint32_t seconds() const { return seconds_; }

 private:
  uint32_t seconds_ = 0;    // the time at countedMs_
  uint32_t countedMs_ = 0;  // millis() that seconds_ belongs to
  uint32_t setMs_ = 0;      // millis() at the last set()
  uint32_t holdMs_ = 0;
  bool valid_ = false;
};

/** @brief Where the own clock got its time, for the web UI and Home Assistant */
enum TimeSource : uint8_t { TIME_FROM_NONE, TIME_FROM_GPS, TIME_FROM_NTP, TIME_FROM_PHONE, TIME_FROM_TEST };

/**
 * @struct ClockCommand
 * @brief A test command typed in the serial monitor, see parseClockCommand()
 */
struct ClockCommand {
  char type;        // 't' sets the time, 'd' sets the date, 'g' goes back to the GPS time
  uint16_t year;    // 'd' only
  uint8_t month;    // 'd' only
  uint8_t day;      // 'd' only
  uint8_t hour;     // 't' only
  uint8_t minute;   // 't' only
  uint8_t second;   // 't' only
};

/**
 * @brief Reads a test command: "t HH:MM:SS" sets the local time,
 * "d YYYY-MM-DD" sets the local date and "g" goes back to the GPS time.
 * The numbers may be split by spaces, ':' or '-', and may drop the
 * leading 0 ("t 6:29:50"). Each command fits in the Nano's 16 byte serial
 * receive buffer.
 * @param line the line without its line end
 * @return false if the line is not one of these or a value is out of range
 */
bool parseClockCommand(const char* line, ClockCommand* command);

/**
 * @brief The local time a 't' or 'd' command sets: 't' keeps the date, 'd' keeps the
 * time of day. Inline, so the Nano's code stays the same size.
 * @param startLocal the clock's local seconds from 2000-01-01 when the command came
 */
inline uint32_t clockCommandLocalSeconds(uint32_t startLocal, const ClockCommand& command) {
  uint32_t secondOfDay = startLocal % 86400UL;
  if (command.type == 't') {
    return startLocal - secondOfDay + command.hour * 3600UL + command.minute * 60UL + command.second;
  }
  return secondsSince2000(command.year, command.month, command.day, 0, 0, 0) + secondOfDay;
}

/**
 * @brief Power cycle count to store for this boot
 * @param stored Value read from EEPROM. A blank EEPROM (0xFFFFFFFF) or any
 * value above 2 x threshold counts as 0
 */
uint32_t nextBootCount(uint32_t stored, uint32_t threshold);

/**
 * @brief Adds a time like "06:29" to text. 12 hour time also has the leading
 * 0, like the clock: 18:05 shows as "06:05".
 * @param hour Hour in 24 hour form (0 to 23)
 */
void addHourMinute(TextWriter& text, uint8_t hour, uint8_t minute, bool is24h);

/**
 * @brief Writes a date like "WED 25th MAR 2026"
 * @param weekday 0 = Sunday; values above 6 show as Saturday
 * @param month 1 = January; values out of 1 to 12 are clamped
 */
void formatDate(char* buf, size_t size, uint8_t weekday, uint8_t day, uint8_t month, uint16_t year);

/** @brief Writes a date and time like "2026-12-06T17:08:01", for the serial log */
void formatTimestamp(char* buf, size_t size, const DateTimeParts& time);

/** @brief Writes "12 SATS SEEN" */
void formatSatsSeen(char* buf, size_t size, uint16_t sats);

/** @brief Writes "WAITING FOR GPS TIME  12 SATS SEEN" */
void formatWaitingForTime(char* buf, size_t size, uint16_t sats);

/** @brief Writes "SNOOZE 06:39", see addHourMinute() */
void formatSnooze(char* buf, size_t size, uint8_t hour, uint8_t minute, bool is24h);

/**
 * @brief True if the hour is in the night, from nightStart until just
 * before nightEnd. The night may go past midnight, for example 21 to 7.
 */
bool isNightHour(uint8_t hour, uint8_t nightStart, uint8_t nightEnd);

/** Size of the moon picture: 8x8 pixels, one byte per row */
#define MOON_ICON_SIZE 8

/**
 * @brief Where the moon is in its cycle, in 65536 steps: 0 = new moon,
 * 16384 = first quarter, 32768 = full moon, 49152 = last quarter, 65535 =
 * almost new moon again. Worked out from the time since a known new moon and
 * the average cycle of 29.53 days, so it is right to within about a day.
 * @param utcSeconds UTC time in seconds from 2000-01-01, see secondsSince2000()
 */
uint16_t moonPhase(uint32_t utcSeconds);

/** @brief The lit part of the moon in percent, 0 to 100 */
uint8_t moonLitPercent(uint16_t phase);

/** @brief Writes the phase name and lit percent, for example "WAXING GIBBOUS 85%" */
void formatMoonPhase(char* buf, size_t size, uint16_t phase);

/**
 * @brief Works out the 8x8 moon picture for a point in the moon cycle.
 * While waxing the right side is lit, while waning the left side, as seen
 * from the northern hemisphere. Near new moon, when nothing is lit, the
 * picture is the outline of the moon.
 * @param rows Output, one byte per row; the top bit is the left pixel
 */
void buildMoonIcon(uint16_t phase, uint8_t rows[MOON_ICON_SIZE]);

#endif // CLOCK_LOGIC_H
