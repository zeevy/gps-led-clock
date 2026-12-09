// Unit tests for the time zone rules in lib/WifiLogic/TimeZone. They run on the PC: pio test -e native
// The expected offsets come from the IANA zone database (Python zoneinfo).

#include <unity.h>

#include "TimeZone.h"

void setUp() {}
void tearDown() {}

static void test_zone_without_daylight_saving() {
  setZoneRule("IST-5:30");  // Asia/Kolkata
  TEST_ASSERT_EQUAL_INT32(19800, zoneOffsetSeconds(849960000));  // 2026-12-07 12:00 UTC
  setZoneRule("");
  TEST_ASSERT_EQUAL_INT32(0, zoneOffsetSeconds(849960000));
}

static void test_zones_with_daylight_saving() {
  setZoneRule("AEST-10AEDT,M10.1.0,M4.1.0/3");  // Australia/Sydney
  TEST_ASSERT_EQUAL_INT32(39600, zoneOffsetSeconds(849960000));  // December: UTC+11
  TEST_ASSERT_EQUAL_INT32(36000, zoneOffsetSeconds(835358400));  // June: UTC+10
  TEST_ASSERT_EQUAL_INT32(39600, zoneOffsetSeconds(828633599));  // 2026-04-05 02:59:59 local, summer time
  TEST_ASSERT_EQUAL_INT32(36000, zoneOffsetSeconds(828633600));  // one second later the clock goes back

  setZoneRule("GMT0BST,M3.5.0/1,M10.5.0");  // Europe/London
  TEST_ASSERT_EQUAL_INT32(0, zoneOffsetSeconds(821793600));     // January
  TEST_ASSERT_EQUAL_INT32(3600, zoneOffsetSeconds(837432000));  // July
  TEST_ASSERT_EQUAL_INT32(0, zoneOffsetSeconds(828061199));     // 2026-03-29 00:59:59 UTC
  TEST_ASSERT_EQUAL_INT32(3600, zoneOffsetSeconds(828061200));  // 01:00 UTC: 02:00 summer time

  setZoneRule("EST5EDT,M3.2.0,M11.1.0");  // America/New_York
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(821793600));
  TEST_ASSERT_EQUAL_INT32(-14400, zoneOffsetSeconds(837432000));
}

// West of UTC the first hours of 2000 are still 1999-12-31 in local time
static void test_zone_west_of_utc_on_the_first_day_of_2000() {
  setZoneRule("EST5EDT,M3.2.0,M11.1.0");  // America/New_York
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(0));      // 1999-12-31 19:00 local
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(17999));  // 23:59:59 local
  TEST_ASSERT_EQUAL_INT32(-18000, zoneOffsetSeconds(18000));  // local midnight
  setZoneRule("PST8PDT,M3.2.0,M11.1.0");  // America/Los_Angeles
  TEST_ASSERT_EQUAL_INT32(-28800, zoneOffsetSeconds(0));
}

static void test_zones_with_odd_offsets() {
  setZoneRule("<+1030>-10:30<+11>-11,M10.1.0,M4.1.0");  // Australia/Lord_Howe: 30 minutes of summer time
  TEST_ASSERT_EQUAL_INT32(39600, zoneOffsetSeconds(849960000));
  TEST_ASSERT_EQUAL_INT32(37800, zoneOffsetSeconds(835358400));
  setZoneRule("<+1245>-12:45<+1345>,M9.5.0/2:45,M4.1.0/3:45");  // Pacific/Chatham
  TEST_ASSERT_EQUAL_INT32(49500, zoneOffsetSeconds(849960000));
  TEST_ASSERT_EQUAL_INT32(45900, zoneOffsetSeconds(835358400));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_zone_without_daylight_saving);
  RUN_TEST(test_zones_with_daylight_saving);
  RUN_TEST(test_zone_west_of_utc_on_the_first_day_of_2000);
  RUN_TEST(test_zones_with_odd_offsets);
  return UNITY_END();
}
