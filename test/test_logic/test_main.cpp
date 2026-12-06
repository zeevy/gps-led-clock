// Unit tests for lib/ClockLogic. They run on the PC: pio test -e native
// Expected dates and weekdays were checked with Python's datetime module.

#include <string.h>
#include <unity.h>

#include "ClockLogic.h"

void setUp() {}
void tearDown() {}

static void test_ordinal_suffix() {
  TEST_ASSERT_EQUAL_STRING("st", ordinalSuffix(1));
  TEST_ASSERT_EQUAL_STRING("nd", ordinalSuffix(2));
  TEST_ASSERT_EQUAL_STRING("rd", ordinalSuffix(3));
  TEST_ASSERT_EQUAL_STRING("th", ordinalSuffix(4));
  TEST_ASSERT_EQUAL_STRING("th", ordinalSuffix(11));
  TEST_ASSERT_EQUAL_STRING("th", ordinalSuffix(12));
  TEST_ASSERT_EQUAL_STRING("th", ordinalSuffix(13));
  TEST_ASSERT_EQUAL_STRING("st", ordinalSuffix(21));
  TEST_ASSERT_EQUAL_STRING("nd", ordinalSuffix(22));
  TEST_ASSERT_EQUAL_STRING("rd", ordinalSuffix(23));
  TEST_ASSERT_EQUAL_STRING("st", ordinalSuffix(31));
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

static void test_moon_phase_text() {
  const uint32_t newMoon = secondsSince2000(2000, 1, 6, 18, 14, 0);
  const uint32_t cycle = 2551443UL;
  char buf[24];

  formatMoonPhase(buf, sizeof(buf), moonCyclePart(newMoon));
  TEST_ASSERT_EQUAL_STRING("NEW MOON 0%", buf);
  formatMoonPhase(buf, sizeof(buf), moonCyclePart(newMoon + cycle / 4));
  TEST_ASSERT_EQUAL_STRING("FIRST QUARTER 50%", buf);
  formatMoonPhase(buf, sizeof(buf), moonCyclePart(newMoon + cycle / 2));
  TEST_ASSERT_EQUAL_STRING("FULL MOON 100%", buf);
  formatMoonPhase(buf, sizeof(buf), moonCyclePart(newMoon + 100 * cycle));   // 100 cycles later, new moon again
  TEST_ASSERT_EQUAL_STRING("NEW MOON 0%", buf);
  // 6 Dec 2026 12:40 UTC, 3 days before the new moon of 9 Dec
  formatMoonPhase(buf, sizeof(buf), moonCyclePart(secondsSince2000(2026, 12, 6, 12, 40, 5)));
  TEST_ASSERT_EQUAL_STRING("WANING CRESCENT 9%", buf);
}

static void assertIcon(const uint8_t* expected, float cyclePart) {
  uint8_t rows[MOON_ICON_SIZE];
  buildMoonIcon(cyclePart, rows);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, rows, MOON_ICON_SIZE);
}

static void test_moon_icon() {
  const uint8_t outline[] = { 0x3C, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3C };
  const uint8_t rightHalf[] = { 0x0C, 0x0E, 0x0F, 0x0F, 0x0F, 0x0F, 0x0E, 0x0C };
  const uint8_t full[] = { 0x3C, 0x7E, 0xFF, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C };
  const uint8_t leftHalf[] = { 0x30, 0x70, 0xF0, 0xF0, 0xF0, 0xF0, 0x70, 0x30 };
  assertIcon(outline, 0.0f);      // new moon: nothing lit, so the outline
  assertIcon(rightHalf, 0.25f);   // first quarter: right half lit
  assertIcon(full, 0.5f);         // full moon
  assertIcon(leftHalf, 0.75f);    // last quarter: left half lit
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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_days_in_month);
  RUN_TEST(test_own_clock_counts_seconds);
  RUN_TEST(test_own_clock_runs_for_the_hold_time);
  RUN_TEST(test_own_clock_across_the_millis_wrap);
  RUN_TEST(test_own_clock_with_no_limit);
  RUN_TEST(test_parse_clock_command);
  RUN_TEST(test_parse_clock_command_rejects_bad_lines);
  RUN_TEST(test_ordinal_suffix);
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
