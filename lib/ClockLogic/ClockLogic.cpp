/**
 * @file ClockLogic.cpp
 * @brief Clock logic that needs no hardware (see ClockLogic.h)
 *
 * @license MIT
 */

#include "ClockLogic.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "FlashTables.h"

// 3 letters each
static const char WEEKDAY_NAMES[] IN_FLASH = "SUNMONTUEWEDTHUFRISAT";
static const char MONTH_NAMES[] IN_FLASH = "JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";

// One name for each eighth of the moon cycle, starting at new moon
static const char MOON_PHASE_NAMES[8][16] IN_FLASH = {
  "NEW MOON", "WAXING CRESCENT", "FIRST QUARTER", "WAXING GIBBOUS",
  "FULL MOON", "WANING GIBBOUS", "LAST QUARTER", "WANING CRESCENT"
};

// The moon outline, used when no part of the moon is lit
static const uint8_t MOON_OUTLINE[MOON_ICON_SIZE] IN_FLASH = {
  0x3C, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3C
};

static const uint32_t SECONDS_PER_DAY = 86400UL;
static const uint32_t KNOWN_NEW_MOON = 497640UL;          // 2000-01-06 18:14 UTC, in seconds from 2000-01-01
static const uint32_t MOON_CYCLE_SECONDS = 2551443UL;     // 29.530589 days, new moon to new moon
static const int32_t DAYS_1970_TO_2000 = 10957;
static const float TWO_PI_F = 6.2831853f;

const char* ordinalSuffix(int number) {
  int lastTwoDigits = number % 100;
  if (lastTwoDigits >= 11 && lastTwoDigits <= 13) {
    return "th";
  }
  switch (number % 10) {
    case 1: return "st";
    case 2: return "nd";
    case 3: return "rd";
    default: return "th";
  }
}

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

// Days from 1970-01-01 to a date, and back. These are the well known
// "days from civil" formulas by Howard Hinnant, for years from 1970 on.
static int32_t daysFromCivil(int32_t year, uint8_t month, uint8_t day) {
  year -= month <= 2;
  int32_t era = year / 400;
  int32_t yearOfEra = year - era * 400;
  int32_t dayOfYear = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
  int32_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  return era * 146097 + dayOfEra - 719468;
}

uint32_t secondsSince2000(uint16_t year, uint8_t month, uint8_t day,
                          uint8_t hour, uint8_t minute, uint8_t second) {
  uint32_t days = (uint32_t)(daysFromCivil(year, month, day) - DAYS_1970_TO_2000);
  return days * SECONDS_PER_DAY + hour * 3600UL + minute * 60UL + second;
}

DateTimeParts dateTimeFromSeconds(uint32_t seconds) {
  DateTimeParts parts;
  uint32_t secondOfDay = seconds % SECONDS_PER_DAY;
  parts.hour = secondOfDay / 3600;
  parts.minute = (secondOfDay / 60) % 60;
  parts.second = secondOfDay % 60;

  int32_t days = (int32_t)(seconds / SECONDS_PER_DAY) + DAYS_1970_TO_2000;
  parts.weekday = (days + 4) % 7;  // 1970-01-01 was a Thursday

  days += 719468;
  int32_t era = days / 146097;
  int32_t dayOfEra = days - era * 146097;
  int32_t yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
  int32_t dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
  int32_t monthIndex = (5 * dayOfYear + 2) / 153;  // 0 = March
  parts.day = dayOfYear - (153 * monthIndex + 2) / 5 + 1;
  parts.month = monthIndex < 10 ? monthIndex + 3 : monthIndex - 9;
  parts.year = yearOfEra + era * 400 + (parts.month <= 2);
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
    if (numbers[0] > 23 || numbers[1] > 59 || numbers[2] > 59) return false;
    command->hour = numbers[0];
    command->minute = numbers[1];
    command->second = numbers[2];
    return true;
  }
  // secondsSince2000() works for 2000 to 2135
  uint16_t year = numbers[0];
  uint16_t month = numbers[1];
  uint16_t day = numbers[2];
  if (year < 2000 || year > 2135 || month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month)) {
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

void formatDate(char* buf, size_t size, uint8_t weekday, uint8_t day, uint8_t month, uint16_t year) {
  if (weekday > 6) weekday = 6;
  if (month < 1) month = 1;
  if (month > 12) month = 12;

  char weekdayName[4] = {};
  char monthName[4] = {};
  copyFromFlash(weekdayName, WEEKDAY_NAMES + 3 * weekday, 3);
  copyFromFlash(monthName, MONTH_NAMES + 3 * (month - 1), 3);
  snprintf(buf, size, "%s %u%s %s %u", weekdayName, (unsigned)day, ordinalSuffix(day),
           monthName, (unsigned)year);
}

bool isNightHour(uint8_t hour, uint8_t nightStart, uint8_t nightEnd) {
  if (nightStart > nightEnd) {
    return hour >= nightStart || hour < nightEnd;  // the night goes past midnight
  }
  return hour >= nightStart && hour < nightEnd;
}

float moonCyclePart(uint32_t utcSeconds) {
  uint32_t secondsIntoCycle = (utcSeconds - KNOWN_NEW_MOON) % MOON_CYCLE_SECONDS;
  return (float)secondsIntoCycle / MOON_CYCLE_SECONDS;
}

uint8_t moonLitPercent(float cyclePart) {
  return (uint8_t)((1 - cosf(TWO_PI_F * cyclePart)) / 2 * 100 + 0.5f);
}

void formatMoonPhase(char* buf, size_t size, float cyclePart) {
  uint8_t phaseIndex = (uint8_t)(cyclePart * 8 + 0.5f) % 8;
  char name[16];
  copyFromFlash(name, MOON_PHASE_NAMES[phaseIndex], sizeof(name));
  snprintf(buf, size, "%s %u%%", name, (unsigned)moonLitPercent(cyclePart));
}

// The moon is a circle with a radius of 4 pixels. In each row the line
// between the lit and the dark part sits at halfWidth * cos(2 * PI * cyclePart)
// from the centre. Each pixel is checked at 4 points and is lit when at
// least 2 of them are lit, so thin crescents still show as an arc.
void buildMoonIcon(float cyclePart, uint8_t rows[MOON_ICON_SIZE]) {
  const float radius = MOON_ICON_SIZE / 2.0f;
  float terminator = cosf(TWO_PI_F * cyclePart);  // 1 at new moon, 0 at the quarters, -1 at full moon
  bool waxing = cyclePart < 0.5f;
  bool anyLit = false;

  for (uint8_t row = 0; row < MOON_ICON_SIZE; row++) {
    // Half the width of the moon at the 2 test heights in this row
    float halfWidth[2];
    for (uint8_t subRow = 0; subRow < 2; subRow++) {
      float y = row + 0.25f + 0.5f * subRow - radius;
      float squared = radius * radius - y * y;
      halfWidth[subRow] = squared > 0 ? sqrtf(squared) : 0;
    }

    rows[row] = 0;
    for (uint8_t col = 0; col < MOON_ICON_SIZE; col++) {
      uint8_t litPoints = 0;
      for (uint8_t point = 0; point < 4; point++) {
        float x = col + 0.25f + 0.5f * (point % 2) - radius;
        float edge = halfWidth[point / 2];
        if (fabsf(x) > edge) continue;  // outside the moon
        if (waxing ? (x >= edge * terminator) : (x <= -edge * terminator)) litPoints++;
      }
      if (litPoints >= 2) {
        rows[row] |= 0x80 >> col;
        anyLit = true;
      }
    }
  }

  if (!anyLit) copyFromFlash(rows, MOON_OUTLINE, MOON_ICON_SIZE);
}
