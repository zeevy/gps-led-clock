/**
 * @file ClockLogic.cpp
 * @brief Clock logic that needs no hardware (see ClockLogic.h)
 *
 * @license MIT
 */

#include "ClockLogic.h"

#include <string.h>

#include "FlashTables.h"
#include "TextWriter.h"

// 3 letters each
static const char WEEKDAY_NAMES[] IN_FLASH = "SUNMONTUEWEDTHUFRISAT";
static const char MONTH_NAMES[] IN_FLASH = "JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";

// 2 letters each: the suffix for a day ending in 0 or 4 to 9, 1, 2 and 3
static const char ORDINAL_SUFFIXES[] IN_FLASH = "thstndrd";

// One name for each eighth of the moon cycle, starting at new moon
static const char MOON_PHASE_NAMES[8][16] IN_FLASH = {
  "NEW MOON", "WAXING CRESCENT", "FIRST QUARTER", "WAXING GIBBOUS",
  "FULL MOON", "WANING GIBBOUS", "LAST QUARTER", "WANING CRESCENT"
};

// The moon outline, used when no part of the moon is lit
static const uint8_t MOON_OUTLINE[MOON_ICON_SIZE] IN_FLASH = {
  0x3C, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3C
};

// cos() for a quarter turn in 32 steps, 32768 = 1: COS_QUARTER[i] = 32768 * cos(i / 32 * 90 degrees)
static const uint16_t COS_QUARTER[33] IN_FLASH = {
  32768, 32729, 32610, 32413, 32138, 31786, 31357, 30853, 30274, 29622, 28899,
  28106, 27246, 26320, 25330, 24279, 23170, 22006, 20788, 19520, 18205, 16846,
  15447, 14010, 12540, 11039, 9512, 7962, 6393, 4808, 3212, 1608, 0
};

// Half the width of the moon picture at the height y4 of a test point, see
// buildMoonIcon(): MOON_HALF_WIDTH[i] = 256 * sqrt(256 - y4 * y4) for y4 = 2 * i + 1
static const uint16_t MOON_HALF_WIDTH[8] IN_FLASH = {
  4088, 4023, 3891, 3683, 3387, 2974, 2388, 1425
};

static const uint32_t SECONDS_PER_DAY = 86400UL;
static const uint32_t KNOWN_NEW_MOON = 497640UL;          // 2000-01-06 18:14 UTC, in seconds from 2000-01-01
static const uint32_t MOON_CYCLE_SECONDS = 2551443UL;     // 29.530589 days, new moon to new moon

// The date maths counts in years that start on 1 March, so the leap day is the
// last day of its year. The count starts on 1996-03-01, so each block of 4
// years has 365, 365, 365 and then 366 days.
static const uint16_t DAYS_1996_03_01_TO_2000 = 1401;
static const uint16_t DAYS_IN_4_YEARS = 1461;
static const uint16_t FIRST_DAY_AFTER_2100_02_28 = 36584;  // 2100 is not a leap year, so this is 2100-03-01

TimeDigits toDigits(uint8_t hour, uint8_t minute, uint8_t second, bool is24h) {
  if (!is24h) {
    hour %= 12;
    if (hour == 0) hour = 12;
  }

  TimeDigits digits;
  digits.hourTens = '0' + hour / 10;
  digits.hourOnes = '0' + hour % 10;
  digits.minTens = '0' + minute / 10;
  digits.minOnes = '0' + minute % 10;
  digits.secTens = '0' + second / 10;
  digits.secOnes = '0' + second % 10;
  return digits;
}

uint16_t daysSince2000(uint16_t year, uint8_t month, uint8_t day) {
  // Years start on 1 March: January and February count with the year before
  uint16_t yearsSince1996 = year - 1996 - (month <= 2);
  uint8_t monthsSinceMarch = month > 2 ? month - 3 : month + 9;
  uint16_t dayOfYear = (153 * monthsSinceMarch + 2) / 5 + day - 1;
  uint16_t days = 365 * yearsSince1996 + yearsSince1996 / 4 + dayOfYear - DAYS_1996_03_01_TO_2000;
  return days >= FIRST_DAY_AFTER_2100_02_28 ? days - 1 : days;
}

uint32_t secondsSince2000(uint16_t year, uint8_t month, uint8_t day,
                          uint8_t hour, uint8_t minute, uint8_t second) {
  return daysSince2000(year, month, day) * SECONDS_PER_DAY + hour * 3600UL + minute * 60UL + second;
}

DateTimeParts dateTimeFromSeconds(uint32_t seconds) {
  DateTimeParts parts;
  uint32_t secondOfDay = seconds % SECONDS_PER_DAY;
  parts.hour = secondOfDay / 3600;
  parts.minute = (secondOfDay / 60) % 60;
  parts.second = secondOfDay % 60;

  uint16_t day = seconds / SECONDS_PER_DAY;
  parts.weekday = weekdayOf(day);

  // Put back the 2100-02-29 that daysSince2000() leaves out, so every 4th year has a leap day
  uint16_t daysSince1996 = day + DAYS_1996_03_01_TO_2000 + (day >= FIRST_DAY_AFTER_2100_02_28);
  uint16_t blocks = daysSince1996 / DAYS_IN_4_YEARS;
  uint16_t dayOfBlock = daysSince1996 % DAYS_IN_4_YEARS;
  uint8_t yearOfBlock = (dayOfBlock - dayOfBlock / (DAYS_IN_4_YEARS - 1)) / 365;  // the leap day stays in year 3
  uint16_t dayOfYear = dayOfBlock - 365 * yearOfBlock;
  uint8_t monthsSinceMarch = (5 * dayOfYear + 2) / 153;
  parts.day = dayOfYear - (153 * monthsSinceMarch + 2) / 5 + 1;
  parts.month = monthsSinceMarch < 10 ? monthsSinceMarch + 3 : monthsSinceMarch - 9;
  parts.year = 1996 + 4 * blocks + yearOfBlock + (parts.month <= 2);
  return parts;
}

uint8_t daysInMonth(uint16_t year, uint8_t month) {
  if (month == 2) {
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return leap ? 29 : 28;
  }
  return (month == 4 || month == 6 || month == 9 || month == 11) ? 30 : 31;
}

uint8_t weekdayOf(uint16_t day) {
  return (day + 6) % 7;  // 2000-01-01, day 0, was a Saturday
}

void OwnClock::set(uint32_t seconds, uint32_t nowMs, uint32_t holdMs) {
  seconds_ = seconds;
  countedMs_ = nowMs;
  setMs_ = nowMs;
  holdMs_ = holdMs;
  valid_ = true;
}

bool OwnClock::update(uint32_t nowMs) {
  if (!valid_) return false;
  // The loop reads millis() before a sync sets the clock, so nowMs can be a little older
  // than the set. That counts as no time passed: unsigned it would be 49.7 days. The
  // hold was checked already at that later millis().
  if ((int32_t)(nowMs - countedMs_) < 0) return true;
  if (holdMs_ != 0 && nowMs - setMs_ >= holdMs_) {
    valid_ = false;
    return false;
  }
  uint32_t wholeSeconds = (nowMs - countedMs_) / 1000;
  seconds_ += wholeSeconds;
  countedMs_ += wholeSeconds * 1000;
  return true;
}

bool parseClockCommand(const char* line, ClockCommand* command) {
  command->type = line[0];
  if (line[0] == 'g') return line[1] == '\0';
  if (line[0] != 't' && line[0] != 'd') return false;

  // Three numbers split by spaces, ':' or '-', for example "t 06:29:50" or "d 2026-12-07"
  uint16_t numbers[3] = {0, 0, 0};
  uint8_t count = 0;
  bool inNumber = false;
  for (const char* p = line + 1; *p != '\0'; p++) {
    if (*p >= '0' && *p <= '9') {
      if (!inNumber) {
        if (count == 3) return false;
        count++;
        inNumber = true;
      }
      uint16_t& number = numbers[count - 1];
      if (number > 999) return false;  // more than 4 digits
      number = number * 10 + (*p - '0');
    } else if (*p == ' ' || *p == ':' || *p == '-') {
      inNumber = false;
    } else {
      return false;
    }
  }
  if (count != 3) return false;

  if (line[0] == 't') {
    if (numbers[0] > LAST_HOUR || numbers[1] > LAST_MINUTE || numbers[2] > 59) return false;
    command->hour = numbers[0];
    command->minute = numbers[1];
    command->second = numbers[2];
    return true;
  }
  // secondsSince2000() works for 2000 to LAST_YEAR
  uint16_t year = numbers[0];
  uint16_t month = numbers[1];
  uint16_t day = numbers[2];
  if (year < 2000 || year > LAST_YEAR || month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month)) {
    return false;
  }
  command->year = year;
  command->month = month;
  command->day = day;
  return true;
}

uint32_t nextBootCount(uint32_t stored, uint32_t threshold) {
  return (stored > threshold * 2 ? 0 : stored) + 1;
}

// Adds entry number index of a flash table of texts that are each length letters long, with no '\0'
static void addFlashEntry(TextWriter& text, const char* table, uint8_t index, uint8_t length) {
  const char* entry = table + index * length;
  for (uint8_t i = 0; i < length; i++) text.addChar(readFlashByte(entry + i));
}

void addHourMinute(TextWriter& text, uint8_t hour, uint8_t minute, bool is24h) {
  TimeDigits digits = toDigits(hour, minute, 0, is24h);
  text.addChar(digits.hourTens);
  text.addChar(digits.hourOnes);
  text.addChar(':');
  text.addChar(digits.minTens);
  text.addChar(digits.minOnes);
}

void formatDate(char* buf, size_t size, uint8_t weekday, uint8_t day, uint8_t month, uint16_t year) {
  if (weekday > 6) weekday = 6;
  if (month < 1) month = 1;
  if (month > 12) month = 12;

  // 1st, 2nd, 3rd, 4th to 20th (11th, 12th and 13th too), 21st, 22nd, 23rd, 24th to 30th, 31st
  uint8_t lastDigit = day % 10;
  uint8_t suffix = (lastDigit <= 3 && day / 10 % 10 != 1) ? lastDigit : 0;

  TextWriter text(buf, size);
  addFlashEntry(text, WEEKDAY_NAMES, weekday, 3);
  text.addChar(' ');
  text.addNumber(day);
  addFlashEntry(text, ORDINAL_SUFFIXES, suffix, 2);
  text.addChar(' ');
  addFlashEntry(text, MONTH_NAMES, month - 1, 3);
  text.addChar(' ');
  text.addNumber(year);
}

void formatTimestamp(char* buf, size_t size, const DateTimeParts& time) {
  TextWriter text(buf, size);
  text.addNumber(time.year, 4);
  text.addChar('-');
  text.addNumber(time.month, 2);
  text.addChar('-');
  text.addNumber(time.day, 2);
  text.addChar('T');
  text.addNumber(time.hour, 2);
  text.addChar(':');
  text.addNumber(time.minute, 2);
  text.addChar(':');
  text.addNumber(time.second, 2);
}

static void addSatsSeen(TextWriter& text, uint16_t sats) {
  text.addNumber(sats);
  text.addFlash(FLASH_TEXT(" SATS SEEN"));
}

void formatSatsSeen(char* buf, size_t size, uint16_t sats) {
  TextWriter text(buf, size);
  addSatsSeen(text, sats);
}

void formatWaitingForTime(char* buf, size_t size, uint16_t sats) {
  TextWriter text(buf, size);
  text.addFlash(FLASH_TEXT("WAITING FOR GPS TIME  "));
  addSatsSeen(text, sats);
}

void formatSnooze(char* buf, size_t size, uint8_t hour, uint8_t minute, bool is24h) {
  TextWriter text(buf, size);
  text.addFlash(FLASH_TEXT("SNOOZE "));
  addHourMinute(text, hour, minute, is24h);
}

bool isNightHour(uint8_t hour, uint8_t nightStart, uint8_t nightEnd) {
  if (nightStart > nightEnd) {
    return hour >= nightStart || hour < nightEnd;  // the night goes past midnight
  }
  return hour >= nightStart && hour < nightEnd;
}

uint16_t moonPhase(uint32_t utcSeconds) {
  // secondsIntoCycle * 65536 / MOON_CYCLE_SECONDS does not fit in 32 bits, so it
  // is done in 2 parts of 256: the whole part, then the rest
  uint32_t secondsIntoCycle = (utcSeconds - KNOWN_NEW_MOON) % MOON_CYCLE_SECONDS;
  uint32_t scaled = secondsIntoCycle << 8;
  return ((scaled / MOON_CYCLE_SECONDS) << 8) + ((scaled % MOON_CYCLE_SECONDS) << 8) / MOON_CYCLE_SECONDS;
}

// cos() of a moon phase, 32768 = 1: 32768 at new moon, 0 at the quarters, -32768 at full moon.
// Reads the quarter table and draws a straight line between its steps.
static int32_t moonCos(uint16_t phase) {
  uint16_t quarterTurn = phase & 0x3FFF;  // 0 to 16383 is 0 to 90 degrees
  uint8_t quarter = phase >> 14;
  if (quarter == 1 || quarter == 3) quarterTurn = 16384 - quarterTurn;  // cos(90 + a) = -cos(90 - a), cos(270 + a) = cos(90 - a)

  uint8_t step = quarterTurn >> 9;  // 512 phase steps per table step
  int32_t value = readFlashWord(&COS_QUARTER[step]);
  if (step < 32) {
    int32_t next = readFlashWord(&COS_QUARTER[step + 1]);
    value += ((next - value) * (int32_t)(quarterTurn & 0x1FF)) >> 9;
  }
  return (quarter == 1 || quarter == 2) ? -value : value;
}

uint8_t moonLitPercent(uint16_t phase) {
  // (1 - cos) / 2 * 100, rounded
  return ((32768 - moonCos(phase)) * 100 + 32768) >> 16;
}

void formatMoonPhase(char* buf, size_t size, uint16_t phase) {
  uint8_t phaseIndex = (((uint32_t)phase + 4096) >> 13) & 7;  // each name covers an eighth, centred on its phase
  TextWriter text(buf, size);
  text.addFlash(MOON_PHASE_NAMES[phaseIndex]);
  text.addChar(' ');
  text.addNumber(moonLitPercent(phase));
  text.addChar('%');
}

// The moon is a circle with a radius of 4 pixels. In each row the line
// between the lit and the dark part sits at halfWidth * cos(phase) from the
// centre. Each pixel is checked at 4 points and is lit when at least 2 of
// them are lit, so thin crescents still show as an arc.
//
// All in whole numbers: x4 and y4 are 4 times the distance of a test point
// from the centre, odd numbers from -15 to 15. A point is in the moon when
// x4 * x4 + y4 * y4 <= 16 * 16. It is lit while waxing when
// x >= halfWidth * cos, that is x4 * 32768 * 256 >= MOON_HALF_WIDTH * moonCos().
void buildMoonIcon(uint16_t phase, uint8_t rows[MOON_ICON_SIZE]) {
  int32_t terminator = moonCos(phase);
  bool waxing = phase < 32768;
  bool anyLit = false;

  for (uint8_t row = 0; row < MOON_ICON_SIZE; row++) {
    rows[row] = 0;
    for (uint8_t col = 0; col < MOON_ICON_SIZE; col++) {
      uint8_t litPoints = 0;
      for (uint8_t point = 0; point < 4; point++) {
        int8_t y4 = 4 * row + 1 + 2 * (point / 2) - 16;
        int8_t x4 = 4 * col + 1 + 2 * (point % 2) - 16;
        if (x4 * x4 + y4 * y4 > 256) continue;  // outside the moon
        int32_t x = (int32_t)x4 * 32768 * 256;
        int32_t edge = readFlashWord(&MOON_HALF_WIDTH[(y4 < 0 ? -y4 : y4) / 2]) * terminator;
        if (waxing ? (x >= edge) : (x <= -edge)) litPoints++;
      }
      if (litPoints >= 2) {
        rows[row] |= 0x80 >> col;
        anyLit = true;
      }
    }
  }

  if (!anyLit) copyFromFlash(rows, MOON_OUTLINE, MOON_ICON_SIZE);
}
