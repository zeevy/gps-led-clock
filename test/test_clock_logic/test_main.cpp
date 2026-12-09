// Unit tests for lib/ClockLogic/ClockLogic: dates, digits, status texts, the moon,
// the own clock and the serial commands. They run on the PC: pio test -e native
// Expected dates and weekdays were checked with Python's datetime module.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "ClockLogic.h"
#include "TextWriter.h"

void setUp() {}
void tearDown() {}

static void test_date_ordinal_suffix() {
  const char* expected[32] = {
    "", "st", "nd", "rd", "th", "th", "th", "th", "th", "th", "th",
    "th", "th", "th", "th", "th", "th", "th", "th", "th", "th",   // 11th, 12th and 13th too
    "st", "nd", "rd", "th", "th", "th", "th", "th", "th", "th", "st"
  };
  for (uint8_t day = 1; day <= 31; day++) {
    char buf[32];
    char want[32];
    formatDate(buf, sizeof(buf), 1, day, 3, 2026);
    snprintf(want, sizeof(want), "MON %u%s MAR 2026", day, expected[day]);
    TEST_ASSERT_EQUAL_STRING(want, buf);
  }
}

static void test_add_hour_minute() {
  char buf[16];
  TextWriter morning(buf, sizeof(buf));
  addHourMinute(morning, 6, 29, false);
  TEST_ASSERT_EQUAL_STRING("06:29", buf);  // 12 hour time keeps the leading 0 like the clock

  TextWriter evening(buf, sizeof(buf));
  addHourMinute(evening, 18, 5, false);
  addHourMinute(evening, 18, 5, true);
  TEST_ASSERT_EQUAL_STRING("06:0518:05", buf);

  TextWriter midnight(buf, sizeof(buf));
  addHourMinute(midnight, 0, 4, false);
  addHourMinute(midnight, 0, 4, true);
  TEST_ASSERT_EQUAL_STRING("12:0400:04", buf);
}

static void test_status_texts() {
  char buf[40];
  formatSatsSeen(buf, sizeof(buf), 12);
  TEST_ASSERT_EQUAL_STRING("12 SATS SEEN", buf);
  formatSatsSeen(buf, sizeof(buf), 0);
  TEST_ASSERT_EQUAL_STRING("0 SATS SEEN", buf);
  formatWaitingForTime(buf, sizeof(buf), 11);
  TEST_ASSERT_EQUAL_STRING("WAITING FOR GPS TIME  11 SATS SEEN", buf);
  formatSnooze(buf, sizeof(buf), 18, 39, true);
  TEST_ASSERT_EQUAL_STRING("SNOOZE 18:39", buf);
  formatSnooze(buf, sizeof(buf), 18, 39, false);
  TEST_ASSERT_EQUAL_STRING("SNOOZE 06:39", buf);

  char small[16];  // the size src/Scrolls.cpp uses
  formatSatsSeen(small, sizeof(small), 999);
  TEST_ASSERT_EQUAL_STRING("999 SATS SEEN", small);
  formatSnooze(small, sizeof(small), 23, 59, true);
  TEST_ASSERT_EQUAL_STRING("SNOOZE 23:59", small);
}

static void test_format_timestamp() {
  char buf[20];  // the size src/Display.cpp uses
  formatTimestamp(buf, sizeof(buf), dateTimeFromSeconds(secondsSince2000(2026, 12, 6, 17, 8, 1)));
  TEST_ASSERT_EQUAL_STRING("2026-12-06T17:08:01", buf);
  formatTimestamp(buf, sizeof(buf), dateTimeFromSeconds(0));
  TEST_ASSERT_EQUAL_STRING("2000-01-01T00:00:00", buf);
}

static void assertDigits(const char* expected, const TimeDigits& d) {
  char actual[7] = { (char)d.hourTens, (char)d.hourOnes, (char)d.minTens,
                     (char)d.minOnes, (char)d.secTens, (char)d.secOnes, '\0' };
  TEST_ASSERT_EQUAL_STRING(expected, actual);
}

static void test_to_digits_12_hour() {
  assertDigits("120509", toDigits(0, 5, 9, false));    // midnight shows 12
  assertDigits("120000", toDigits(12, 0, 0, false));   // noon shows 12
  assertDigits("014500", toDigits(13, 45, 0, false));
  assertDigits("115959", toDigits(23, 59, 59, false));
}

static void test_to_digits_24_hour() {
  assertDigits("000509", toDigits(0, 5, 9, true));
  assertDigits("134500", toDigits(13, 45, 0, true));
  assertDigits("235959", toDigits(23, 59, 59, true));
}

static void test_seconds_since_2000() {
  TEST_ASSERT_EQUAL_UINT32(0, secondsSince2000(2000, 1, 1, 0, 0, 0));
  TEST_ASSERT_EQUAL_UINT32(497640, secondsSince2000(2000, 1, 6, 18, 14, 0));
  TEST_ASSERT_EQUAL_UINT32(762566399, secondsSince2000(2024, 2, 29, 23, 59, 59));   // leap day
  TEST_ASSERT_EQUAL_UINT32(849876005, secondsSince2000(2026, 12, 6, 12, 40, 5));
  TEST_ASSERT_EQUAL_UINT32(3160857600UL, secondsSince2000(2100, 3, 1, 0, 0, 0));    // 2100 is not a leap year
  TEST_ASSERT_EQUAL_UINT32(4291747199UL, secondsSince2000(2135, 12, 31, 23, 59, 59));
}

static void assertDateTime(uint16_t year, uint8_t month, uint8_t day, uint8_t hour,
                           uint8_t minute, uint8_t second, uint8_t weekday, const DateTimeParts& t) {
  TEST_ASSERT_EQUAL_UINT16(year, t.year);
  TEST_ASSERT_EQUAL_UINT8(month, t.month);
  TEST_ASSERT_EQUAL_UINT8(day, t.day);
  TEST_ASSERT_EQUAL_UINT8(hour, t.hour);
  TEST_ASSERT_EQUAL_UINT8(minute, t.minute);
  TEST_ASSERT_EQUAL_UINT8(second, t.second);
  TEST_ASSERT_EQUAL_UINT8(weekday, t.weekday);
}

static void test_date_time_from_seconds() {
  assertDateTime(2000, 1, 1, 0, 0, 0, 6, dateTimeFromSeconds(0));                  // Saturday
  assertDateTime(2024, 2, 29, 23, 59, 59, 4, dateTimeFromSeconds(762566399));      // Thursday
  assertDateTime(2026, 12, 6, 12, 40, 5, 0, dateTimeFromSeconds(849876005));       // Sunday
  assertDateTime(2100, 3, 1, 0, 0, 0, 1, dateTimeFromSeconds(3160857600UL));       // Monday
  assertDateTime(2135, 12, 31, 23, 59, 59, 6, dateTimeFromSeconds(4291747199UL));  // Saturday
}

static void test_time_zone_offset_crosses_the_year() {
  // 20:00 UTC on 31 Dec 2026 plus 5:30 is 01:30 on Friday 1 Jan 2027
  uint32_t local = secondsSince2000(2026, 12, 31, 20, 0, 0) + 19800;
  assertDateTime(2027, 1, 1, 1, 30, 0, 5, dateTimeFromSeconds(local));
}

static void test_next_boot_count() {
  TEST_ASSERT_EQUAL_UINT32(1, nextBootCount(0xFFFFFFFF, 5));   // blank EEPROM
  TEST_ASSERT_EQUAL_UINT32(1, nextBootCount(0, 5));
  TEST_ASSERT_EQUAL_UINT32(4, nextBootCount(3, 5));
  TEST_ASSERT_EQUAL_UINT32(11, nextBootCount(10, 5));          // 2 x threshold is still valid
  TEST_ASSERT_EQUAL_UINT32(1, nextBootCount(11, 5));           // above that counts as 0
}

static void test_format_date() {
  char buf[32];
  formatDate(buf, sizeof(buf), 3, 25, 3, 2026);
  TEST_ASSERT_EQUAL_STRING("WED 25th MAR 2026", buf);
  formatDate(buf, sizeof(buf), 0, 1, 1, 2026);
  TEST_ASSERT_EQUAL_STRING("SUN 1st JAN 2026", buf);
  formatDate(buf, sizeof(buf), 9, 2, 13, 2026);   // out of range values are clamped
  TEST_ASSERT_EQUAL_STRING("SAT 2nd DEC 2026", buf);
  formatDate(buf, sizeof(buf), 1, 3, 0, 2026);
  TEST_ASSERT_EQUAL_STRING("MON 3rd JAN 2026", buf);
}

static void test_is_night_hour() {
  // Night from 21:00 until 06:59, past midnight
  TEST_ASSERT_TRUE(isNightHour(21, 21, 7));
  TEST_ASSERT_TRUE(isNightHour(0, 21, 7));
  TEST_ASSERT_TRUE(isNightHour(6, 21, 7));
  TEST_ASSERT_FALSE(isNightHour(7, 21, 7));
  TEST_ASSERT_FALSE(isNightHour(20, 21, 7));
  // Night from 01:00 until 05:59, inside one day
  TEST_ASSERT_TRUE(isNightHour(1, 1, 6));
  TEST_ASSERT_TRUE(isNightHour(5, 1, 6));
  TEST_ASSERT_FALSE(isNightHour(0, 1, 6));
  TEST_ASSERT_FALSE(isNightHour(6, 1, 6));
}

static const uint32_t NEW_MOON = 497640UL;  // 2000-01-06 18:14 UTC

static const uint32_t MOON_CYCLE = 2551443UL;

static void test_moon_phase_text() {
  char buf[24];

  formatMoonPhase(buf, sizeof(buf), moonPhase(NEW_MOON));
  TEST_ASSERT_EQUAL_STRING("NEW MOON 0%", buf);
  formatMoonPhase(buf, sizeof(buf), moonPhase(NEW_MOON + MOON_CYCLE / 4));
  TEST_ASSERT_EQUAL_STRING("FIRST QUARTER 50%", buf);
  formatMoonPhase(buf, sizeof(buf), moonPhase(NEW_MOON + MOON_CYCLE / 2));
  TEST_ASSERT_EQUAL_STRING("FULL MOON 100%", buf);
  formatMoonPhase(buf, sizeof(buf), moonPhase(NEW_MOON + 100 * MOON_CYCLE));   // 100 cycles later, new moon again
  TEST_ASSERT_EQUAL_STRING("NEW MOON 0%", buf);
  // 6 Dec 2026 12:40 UTC, 3 days before the new moon of 9 Dec
  formatMoonPhase(buf, sizeof(buf), moonPhase(secondsSince2000(2026, 12, 6, 12, 40, 5)));
  TEST_ASSERT_EQUAL_STRING("WANING CRESCENT 9%", buf);
}

static void test_moon_phase_steps() {
  // A quarter cycle is 637860.75 seconds and half a cycle 1275721.5, so these are
  // the last second before and the first second after
  TEST_ASSERT_EQUAL_UINT16(0, moonPhase(NEW_MOON));
  TEST_ASSERT_EQUAL_UINT16(16383, moonPhase(NEW_MOON + 637860));
  TEST_ASSERT_EQUAL_UINT16(16384, moonPhase(NEW_MOON + 637861));
  TEST_ASSERT_EQUAL_UINT16(32767, moonPhase(NEW_MOON + 1275721));
  TEST_ASSERT_EQUAL_UINT16(32768, moonPhase(NEW_MOON + 1275722));
  TEST_ASSERT_EQUAL_UINT16(65535, moonPhase(NEW_MOON + MOON_CYCLE - 1));  // the last second of a cycle
  TEST_ASSERT_EQUAL_UINT16(0, moonPhase(NEW_MOON + MOON_CYCLE));
}

static void assertIcon(const uint8_t* expected, uint16_t phase) {
  uint8_t rows[MOON_ICON_SIZE];
  buildMoonIcon(phase, rows);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, rows, MOON_ICON_SIZE);
}

static void test_moon_icon() {
  const uint8_t outline[] = { 0x3C, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3C };
  const uint8_t rightHalf[] = { 0x0C, 0x0E, 0x0F, 0x0F, 0x0F, 0x0F, 0x0E, 0x0C };
  const uint8_t full[] = { 0x3C, 0x7E, 0xFF, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C };
  const uint8_t leftHalf[] = { 0x30, 0x70, 0xF0, 0xF0, 0xF0, 0xF0, 0x70, 0x30 };
  assertIcon(outline, 0);         // new moon: nothing lit, so the outline
  assertIcon(rightHalf, 16384);   // first quarter: right half lit
  assertIcon(full, 32768);        // full moon
  assertIcon(leftHalf, 49152);    // last quarter: left half lit
}

// The float maths the clock used before the whole number version, kept to check it against
struct FloatMoon {
  uint8_t nameIndex;
  uint8_t percent;
  uint8_t rows[MOON_ICON_SIZE];
};

static FloatMoon floatMoon(uint32_t utcSeconds) {
  const float twoPi = 6.2831853f;
  const float radius = MOON_ICON_SIZE / 2.0f;
  float cyclePart = (float)((utcSeconds - NEW_MOON) % MOON_CYCLE) / MOON_CYCLE;
  float terminator = cosf(twoPi * cyclePart);
  bool waxing = cyclePart < 0.5f;
  bool anyLit = false;

  FloatMoon moon;
  moon.nameIndex = (uint8_t)(cyclePart * 8 + 0.5f) % 8;
  moon.percent = (uint8_t)((1 - terminator) / 2 * 100 + 0.5f);
  for (uint8_t row = 0; row < MOON_ICON_SIZE; row++) {
    float halfWidth[2];
    for (uint8_t subRow = 0; subRow < 2; subRow++) {
      float y = row + 0.25f + 0.5f * subRow - radius;
      float squared = radius * radius - y * y;
      halfWidth[subRow] = squared > 0 ? sqrtf(squared) : 0;
    }
    moon.rows[row] = 0;
    for (uint8_t col = 0; col < MOON_ICON_SIZE; col++) {
      uint8_t litPoints = 0;
      for (uint8_t point = 0; point < 4; point++) {
        float x = col + 0.25f + 0.5f * (point % 2) - radius;
        float edge = halfWidth[point / 2];
        if (fabsf(x) > edge) continue;
        if (waxing ? (x >= edge * terminator) : (x <= -edge * terminator)) litPoints++;
      }
      if (litPoints >= 2) {
        moon.rows[row] |= 0x80 >> col;
        anyLit = true;
      }
    }
  }
  if (!anyLit) {
    const uint8_t outline[] = { 0x3C, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3C };
    memcpy(moon.rows, outline, MOON_ICON_SIZE);
  }
  return moon;
}

static uint8_t differentPixels(const uint8_t* a, const uint8_t* b) {
  uint8_t count = 0;
  for (uint8_t row = 0; row < MOON_ICON_SIZE; row++) {
    for (uint8_t bits = a[row] ^ b[row]; bits != 0; bits &= bits - 1) count++;
  }
  return count;
}

// Every hour and half hour of one cycle: the same phase name, the percent off
// by at most 1, and at most 2 pixels of the picture different
static void test_moon_matches_the_float_maths() {
  const char* names[8] = {
    "NEW MOON", "WAXING CRESCENT", "FIRST QUARTER", "WAXING GIBBOUS",
    "FULL MOON", "WANING GIBBOUS", "LAST QUARTER", "WANING CRESCENT"
  };
  uint16_t samples = 0;
  for (uint32_t s = 0; s < MOON_CYCLE; s += 1800) {
    uint32_t at = NEW_MOON + s;
    FloatMoon expected = floatMoon(at);
    uint16_t phase = moonPhase(at);

    char text[24];
    char want[24];
    formatMoonPhase(text, sizeof(text), phase);
    snprintf(want, sizeof(want), "%s ", names[expected.nameIndex]);
    char where[48];
    snprintf(where, sizeof(where), "%lu s after a new moon", (unsigned long)s);
    TEST_ASSERT_EQUAL_STRING_LEN_MESSAGE(want, text, strlen(want), where);
    TEST_ASSERT_UINT8_WITHIN_MESSAGE(1, expected.percent, moonLitPercent(phase), where);

    uint8_t rows[MOON_ICON_SIZE];
    buildMoonIcon(phase, rows);
    TEST_ASSERT_TRUE_MESSAGE(differentPixels(expected.rows, rows) <= 2, where);
    samples++;
  }
  TEST_ASSERT_EQUAL_UINT16(1418, samples);
}

// Every day from 2000-01-01 to 2135-12-31, walked one day at a time with its own calendar
static void test_every_day_2000_to_2135() {
  const uint8_t monthDays[13] = { 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  uint16_t year = 2000;
  uint8_t month = 1;
  uint8_t day = 1;
  uint8_t weekday = 6;  // a Saturday
  uint32_t days = 0;
  while (true) {
    DateTimeParts parts = dateTimeFromSeconds(days * 86400UL + 43200UL);  // noon
    if (parts.year != year || parts.month != month || parts.day != day || parts.weekday != weekday ||
        daysSince2000(year, month, day) != days || secondsSince2000(year, month, day, 12, 0, 0) != days * 86400UL + 43200UL) {
      char message[96];
      snprintf(message, sizeof(message), "day %lu should be %u-%02u-%02u weekday %u, got %u-%02u-%02u weekday %u, days %u",
               (unsigned long)days, year, month, day, weekday, parts.year, parts.month, parts.day, parts.weekday,
               daysSince2000(year, month, day));
      TEST_FAIL_MESSAGE(message);
    }
    if (year == 2135 && month == 12 && day == 31) break;

    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    uint8_t last = month == 2 && leap ? 29 : monthDays[month];
    TEST_ASSERT_EQUAL_UINT8(last, daysInMonth(year, month));
    days++;
    weekday = (weekday + 1) % 7;
    if (++day > last) {
      day = 1;
      if (++month > 12) {
        month = 1;
        year++;
      }
    }
  }
  TEST_ASSERT_EQUAL_UINT32(49672, days);
}

static void test_days_in_month() {
  TEST_ASSERT_EQUAL_UINT8(29, daysInMonth(2024, 2));   // leap year
  TEST_ASSERT_EQUAL_UINT8(28, daysInMonth(2026, 2));
  TEST_ASSERT_EQUAL_UINT8(28, daysInMonth(2100, 2));   // not a leap year
  TEST_ASSERT_EQUAL_UINT8(29, daysInMonth(2000, 2));   // leap year
  TEST_ASSERT_EQUAL_UINT8(30, daysInMonth(2026, 4));
  TEST_ASSERT_EQUAL_UINT8(31, daysInMonth(2026, 12));
}

static void test_own_clock_counts_seconds() {
  OwnClock clock;
  TEST_ASSERT_FALSE(clock.update(0));   // no time before the first set()
  clock.set(1000, 5000, 3600000UL);
  TEST_ASSERT_TRUE(clock.update(5999));
  TEST_ASSERT_EQUAL_UINT32(1000, clock.seconds());
  TEST_ASSERT_TRUE(clock.update(6000));
  TEST_ASSERT_EQUAL_UINT32(1001, clock.seconds());
  TEST_ASSERT_TRUE(clock.update(65000));
  TEST_ASSERT_EQUAL_UINT32(1060, clock.seconds());
}

static void test_own_clock_runs_for_the_hold_time() {
  OwnClock clock;
  clock.set(1000, 0, 3600000UL);
  TEST_ASSERT_TRUE(clock.update(3599999UL));
  TEST_ASSERT_EQUAL_UINT32(1000 + 3599, clock.seconds());
  TEST_ASSERT_FALSE(clock.update(3600000UL));   // 1 hour with no new set()
  TEST_ASSERT_FALSE(clock.update(3600001UL));
  clock.set(9000, 3700000UL, 3600000UL);        // a new GPS time starts it again
  TEST_ASSERT_TRUE(clock.update(3700000UL));
  TEST_ASSERT_EQUAL_UINT32(9000, clock.seconds());
}

static void test_own_clock_across_the_millis_wrap() {
  OwnClock clock;
  clock.set(1000, 0xFFFFF000UL, 3600000UL);   // 4096 ms before millis() wraps
  TEST_ASSERT_TRUE(clock.update(0x00001000UL));  // 8192 ms later
  TEST_ASSERT_EQUAL_UINT32(1008, clock.seconds());
}

// The loop reads millis() first, then a sync may set the clock with a later millis().
// The update with the older value must not count it as 49.7 days (#52).
static void test_own_clock_update_from_before_the_set_counts_no_time() {
  OwnClock clock;
  clock.set(1000, 5000, 0);
  TEST_ASSERT_TRUE(clock.update(4990));
  TEST_ASSERT_EQUAL_UINT32(1000, clock.seconds());
  TEST_ASSERT_TRUE(clock.update(6000));  // counting goes on from the set
  TEST_ASSERT_EQUAL_UINT32(1001, clock.seconds());

  clock.set(2000, 0xFFFFFFF0UL, 0);       // just before millis() wraps
  TEST_ASSERT_TRUE(clock.update(0xFFFFFFE0UL));
  TEST_ASSERT_EQUAL_UINT32(2000, clock.seconds());
  TEST_ASSERT_TRUE(clock.update(0x000003D8UL));  // 1000 ms after the set, past the wrap
  TEST_ASSERT_EQUAL_UINT32(2001, clock.seconds());
}

static void test_own_clock_update_from_before_the_set_keeps_the_hold() {
  OwnClock clock;
  clock.set(1000, 5000, 3600000UL);
  TEST_ASSERT_TRUE(clock.update(4990));  // not 49.7 days past the hold
  TEST_ASSERT_EQUAL_UINT32(1000, clock.seconds());
  TEST_ASSERT_TRUE(clock.update(5000 + 3599999UL));
  TEST_ASSERT_FALSE(clock.update(5000 + 3600000UL));  // the hour still ends on time
}

static void test_own_clock_with_no_limit() {
  OwnClock clock;
  clock.set(0, 0, 0);
  uint32_t ms = 0;
  for (uint32_t hour = 1; hour <= 60 * 24; hour++) {   // 60 days, past the millis() wrap
    ms += 3600000UL;
    TEST_ASSERT_TRUE(clock.update(ms));
  }
  TEST_ASSERT_EQUAL_UINT32(60UL * 86400UL, clock.seconds());
  clock.clear();
  TEST_ASSERT_FALSE(clock.update(ms));
}

static void test_parse_clock_command() {
  ClockCommand c;
  TEST_ASSERT_TRUE(parseClockCommand("t 06:29:50", &c));
  TEST_ASSERT_EQUAL_CHAR('t', c.type);
  TEST_ASSERT_EQUAL_UINT8(6, c.hour);
  TEST_ASSERT_EQUAL_UINT8(29, c.minute);
  TEST_ASSERT_EQUAL_UINT8(50, c.second);
  TEST_ASSERT_TRUE(parseClockCommand("t 6:29:50", &c));
  TEST_ASSERT_EQUAL_UINT8(6, c.hour);

  TEST_ASSERT_TRUE(parseClockCommand("d 2026-12-07", &c));
  TEST_ASSERT_EQUAL_CHAR('d', c.type);
  TEST_ASSERT_EQUAL_UINT16(2026, c.year);
  TEST_ASSERT_EQUAL_UINT8(12, c.month);
  TEST_ASSERT_EQUAL_UINT8(7, c.day);
  TEST_ASSERT_TRUE(parseClockCommand("d 2024-02-29", &c));   // leap day

  TEST_ASSERT_TRUE(parseClockCommand("g", &c));
  TEST_ASSERT_EQUAL_CHAR('g', c.type);
}

static void test_parse_clock_command_rejects_bad_lines() {
  ClockCommand c;
  const char* bad[] = {
    "", "x", "g x", "t", "t 06:29", "t 06:29:50:10", "t 24:00:00", "t 06:60:00",
    "t 06:29:60", "t 12345:00:00", "t 06:29:5a", "d 2026-02-29", "d 2026-13-01",
    "d 2026-12-00", "d 1999-12-31", "d 2136-01-01",
  };
  for (const char* line : bad) {
    TEST_ASSERT_FALSE_MESSAGE(parseClockCommand(line, &c), line);
  }
}

/** The local time a command line sets, from a start time */
static uint32_t commandTime(uint32_t start, const char* line) {
  ClockCommand command;
  TEST_ASSERT_TRUE_MESSAGE(parseClockCommand(line, &command), line);
  return clockCommandLocalSeconds(start, command);
}

static void test_clock_command_sets_the_time_or_the_date() {
  const uint32_t start = 849972010UL;  // 2026-12-07 15:20:10
  TEST_ASSERT_EQUAL_UINT32(849940190UL, commandTime(start, "t 06:29:50"));  // keeps the date
  TEST_ASSERT_EQUAL_UINT32(791652010UL, commandTime(start, "d 2025-01-31"));  // keeps the time of day
  TEST_ASSERT_EQUAL_UINT32(762535210UL, commandTime(start, "d 2024-02-29"));
  TEST_ASSERT_EQUAL_UINT32(start - 15 * 3600UL - 20 * 60UL - 10, commandTime(start, "t 00:00:00"));
  TEST_ASSERT_EQUAL_UINT32(start - 15 * 3600UL - 20 * 60UL - 10 + 86399UL, commandTime(start, "t 23:59:59"));
  // Without a time the clock starts from 1 January of FIRST_YEAR
  TEST_ASSERT_EQUAL_UINT32(757405790UL, commandTime(secondsSince2000(FIRST_YEAR, 1, 1, 0, 0, 0), "t 06:29:50"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_days_in_month);
  RUN_TEST(test_own_clock_counts_seconds);
  RUN_TEST(test_own_clock_runs_for_the_hold_time);
  RUN_TEST(test_own_clock_update_from_before_the_set_counts_no_time);
  RUN_TEST(test_own_clock_update_from_before_the_set_keeps_the_hold);
  RUN_TEST(test_own_clock_across_the_millis_wrap);
  RUN_TEST(test_own_clock_with_no_limit);
  RUN_TEST(test_parse_clock_command);
  RUN_TEST(test_parse_clock_command_rejects_bad_lines);
  RUN_TEST(test_clock_command_sets_the_time_or_the_date);
  RUN_TEST(test_date_ordinal_suffix);
  RUN_TEST(test_add_hour_minute);
  RUN_TEST(test_status_texts);
  RUN_TEST(test_format_timestamp);
  RUN_TEST(test_every_day_2000_to_2135);
  RUN_TEST(test_moon_phase_steps);
  RUN_TEST(test_moon_matches_the_float_maths);
  RUN_TEST(test_to_digits_12_hour);
  RUN_TEST(test_to_digits_24_hour);
  RUN_TEST(test_seconds_since_2000);
  RUN_TEST(test_date_time_from_seconds);
  RUN_TEST(test_time_zone_offset_crosses_the_year);
  RUN_TEST(test_next_boot_count);
  RUN_TEST(test_format_date);
  RUN_TEST(test_is_night_hour);
  RUN_TEST(test_moon_phase_text);
  RUN_TEST(test_moon_icon);
  return UNITY_END();
}
