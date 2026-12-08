// Unit tests for the sun times, the saved position and the light sensor in lib/ClockLogic.
// They run on the PC: pio test -e native
// The expected times come from the NOAA solar calculator formulas (gml.noaa.gov/grad/solcalc),
// worked out in double, in minutes from local midnight.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "ClockLogic.h"
#include "LightSensor.h"
#include "Sun.h"

void setUp() {}
void tearDown() {}

static uint16_t dayOf(uint16_t year, uint8_t month, uint8_t day) {
  return secondsSince2000(year, month, day, 0, 0, 0) / 86400UL;
}

struct SunCase {
  const char* place;
  float latitude;
  float longitude;
  int16_t utcOffsetMinutes;
  uint16_t year;
  uint8_t month;
  uint8_t day;
  float rise;  // -1: the sun does not rise or set that day
  float set;
};

static const SunCase SUN_CASES[] = {
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2026, 12, 7, 389.16f, 1072.76f },
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2026, 6, 21, 354.67f, 1128.13f },
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2026, 3, 20, 383.98f, 1110.44f },
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2026, 12, 21, 396.65f, 1078.53f },
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2027, 2, 28, 396.33f, 1108.26f },
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2026, 5, 10, 355.72f, 1116.52f },
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2035, 9, 1, 368.60f, 1110.77f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2026, 12, 7, 471.53f, 952.16f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2026, 6, 21, 223.09f, 1221.58f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2026, 3, 20, 363.37f, 1093.52f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2026, 12, 21, 483.75f, 953.42f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2027, 2, 28, 408.47f, 1058.52f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2026, 5, 10, 256.64f, 1178.25f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2035, 9, 1, 312.72f, 1127.39f },
  { "TROMSO", 69.6492f, 18.9553f, 60, 2026, 3, 20, 343.87f, 1081.55f },
  { "TROMSO", 69.6492f, 18.9553f, 60, 2027, 2, 28, 435.88f, 999.31f },
  { "TROMSO", 69.6492f, 18.9553f, 60, 2026, 5, 10, 85.14f, 1322.26f },
  { "TROMSO", 69.6492f, 18.9553f, 60, 2035, 9, 1, 240.29f, 1165.40f },
  { "SYDNEY", -33.8688f, 151.2093f, 600, 2026, 12, 7, 277.03f, 1136.08f },
  { "SYDNEY", -33.8688f, 151.2093f, 600, 2026, 6, 21, 419.96f, 1013.83f },
  { "SYDNEY", -33.8688f, 151.2093f, 600, 2026, 3, 20, 357.95f, 1086.94f },
  { "SYDNEY", -33.8688f, 151.2093f, 600, 2026, 12, 21, 280.65f, 1145.43f },
  { "SYDNEY", -33.8688f, 151.2093f, 600, 2027, 2, 28, 341.56f, 1113.46f },
  { "SYDNEY", -33.8688f, 151.2093f, 600, 2026, 5, 10, 396.28f, 1026.57f },
  { "SYDNEY", -33.8688f, 151.2093f, 600, 2035, 9, 1, 374.32f, 1056.91f },
  { "NEW_YORK", 40.7128f, -74.006f, -300, 2026, 12, 7, 426.53f, 988.44f },
  { "NEW_YORK", 40.7128f, -74.006f, -300, 2026, 6, 21, 265.02f, 1170.76f },
  { "NEW_YORK", 40.7128f, -74.006f, -300, 2026, 3, 20, 359.28f, 1088.20f },
  { "NEW_YORK", 40.7128f, -74.006f, -300, 2026, 12, 21, 436.58f, 991.82f },
  { "NEW_YORK", 40.7128f, -74.006f, -300, 2027, 2, 28, 391.73f, 1065.96f },
  { "NEW_YORK", 40.7128f, -74.006f, -300, 2026, 5, 10, 283.97f, 1141.52f },
  { "NEW_YORK", 40.7128f, -74.006f, -300, 2035, 9, 1, 322.96f, 1108.42f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2026, 12, 7, 661.27f, 936.88f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2026, 6, 21, 175.15f, 4.03f },  // sets just after midnight
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2026, 3, 20, 448.59f, 1183.44f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2026, 12, 21, 682.34f, 929.41f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2027, 2, 28, 519.74f, 1122.24f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2026, 5, 10, 269.55f, 1341.27f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2035, 9, 1, 369.54f, 1244.15f },
  { "QUITO", -0.1807f, -78.4678f, -300, 2026, 12, 7, 361.40f, 1089.45f },
  { "QUITO", -0.1807f, -78.4678f, -300, 2026, 6, 21, 372.37f, 1099.12f },
  { "QUITO", -0.1807f, -78.4678f, -300, 2026, 3, 20, 377.98f, 1104.49f },
  { "QUITO", -0.1807f, -78.4678f, -300, 2026, 12, 21, 367.99f, 1096.13f },
  { "QUITO", -0.1807f, -78.4678f, -300, 2027, 2, 28, 382.96f, 1109.79f },
  { "QUITO", -0.1807f, -78.4678f, -300, 2026, 5, 10, 367.02f, 1093.54f },
  { "QUITO", -0.1807f, -78.4678f, -300, 2035, 9, 1, 370.71f, 1097.07f },
  { "WELLINGTON", -41.2865f, 174.7762f, 780, 2026, 12, 7, 341.31f, 1243.30f },
  { "WELLINGTON", -41.2865f, 174.7762f, 780, 2026, 6, 21, 526.87f, 1078.35f },
  { "WELLINGTON", -41.2865f, 174.7762f, 780, 2026, 3, 20, 442.94f, 1173.30f },
  { "WELLINGTON", -41.2865f, 174.7762f, 780, 2026, 12, 21, 343.85f, 1253.64f },
  { "WELLINGTON", -41.2865f, 174.7762f, 780, 2027, 2, 28, 419.88f, 1206.43f },
  { "WELLINGTON", -41.2865f, 174.7762f, 780, 2026, 5, 10, 496.88f, 1097.35f },
  { "WELLINGTON", -41.2865f, 174.7762f, 780, 2035, 9, 1, 466.82f, 1136.06f },
  // Far years: the slow changes are fixed at their 2030 values
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2060, 6, 21, 354.92f, 1128.37f },
  { "BENGALURU", 12.9716f, 77.5946f, 330, 2099, 12, 21, 396.63f, 1078.52f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2060, 6, 21, 223.37f, 1221.76f },
  { "LONDON", 51.5074f, -0.1278f, 0, 2099, 12, 21, 483.67f, 953.47f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2060, 6, 21, 175.54f, 4.00f },
  { "REYKJAVIK", 64.1466f, -21.9426f, 0, 2099, 12, 21, 682.16f, 929.56f },
};

// Minutes between two times of day, the short way round midnight
static float minutesApart(float a, float b) {
  float apart = fabsf(a - b);
  return apart > 720 ? 1440 - apart : apart;
}

// ---------------------------------------------------------------------------
// Sun times
// ---------------------------------------------------------------------------

static void test_sun_times_within_a_minute_of_noaa() {
  float worst = 0;
  for (const SunCase& c : SUN_CASES) {
    SunTimes sun = sunTimes(dayOf(c.year, c.month, c.day), c.latitude, c.longitude, c.utcOffsetMinutes);
    char where[48];
    snprintf(where, sizeof(where), "%s %u-%02u-%02u", c.place, c.year, c.month, c.day);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(SUN_RISES_AND_SETS, sun.day, where);
    TEST_ASSERT_TRUE_MESSAGE(minutesApart(sun.rise, c.rise) <= 1.0f, where);
    TEST_ASSERT_TRUE_MESSAGE(minutesApart(sun.set, c.set) <= 1.0f, where);
    if (minutesApart(sun.rise, c.rise) > worst) worst = minutesApart(sun.rise, c.rise);
    if (minutesApart(sun.set, c.set) > worst) worst = minutesApart(sun.set, c.set);
  }
  char line[48];
  snprintf(line, sizeof(line), "worst gap from NOAA: %.2f min", worst);
  TEST_MESSAGE(line);
}

static void test_no_sunset_in_summer_and_no_sunrise_in_winter() {
  const float lat = 69.6492f, lon = 18.9553f;  // Tromso, Norway
  TEST_ASSERT_EQUAL_UINT8(SUN_UP_ALL_DAY, sunTimes(dayOf(2026, 6, 21), lat, lon, 120).day);
  TEST_ASSERT_EQUAL_UINT8(SUN_DOWN_ALL_DAY, sunTimes(dayOf(2026, 12, 7), lat, lon, 60).day);
  TEST_ASSERT_EQUAL_UINT8(SUN_DOWN_ALL_DAY, sunTimes(dayOf(2026, 12, 21), lat, lon, 60).day);
  TEST_ASSERT_EQUAL_UINT8(SUN_UP_ALL_DAY, sunTimes(dayOf(2026, 12, 21), -80.0f, 0.0f, 0).day);  // Antarctica
  TEST_ASSERT_EQUAL_UINT8(SUN_UP_ALL_DAY, sunTimes(dayOf(2026, 6, 21), 90.0f, 0.0f, 0).day);    // the North Pole
  TEST_ASSERT_EQUAL_UINT8(SUN_DOWN_ALL_DAY, sunTimes(dayOf(2026, 12, 21), 90.0f, 0.0f, 0).day);
}

static void test_sun_is_down() {
  SunTimes day = { SUN_RISES_AND_SETS, 389, 1073 };  // 06:29 to 17:53
  TEST_ASSERT_TRUE(sunIsDown(day, 0));
  TEST_ASSERT_TRUE(sunIsDown(day, 388));
  TEST_ASSERT_FALSE(sunIsDown(day, 389));
  TEST_ASSERT_FALSE(sunIsDown(day, 1072));
  TEST_ASSERT_TRUE(sunIsDown(day, 1073));
  TEST_ASSERT_TRUE(sunIsDown(day, 1439));

  SunTimes pastMidnight = { SUN_RISES_AND_SETS, 175, 4 };  // up at 02:55, down at 00:04 the next night
  TEST_ASSERT_FALSE(sunIsDown(pastMidnight, 0));
  TEST_ASSERT_FALSE(sunIsDown(pastMidnight, 3));
  TEST_ASSERT_TRUE(sunIsDown(pastMidnight, 4));
  TEST_ASSERT_TRUE(sunIsDown(pastMidnight, 174));
  TEST_ASSERT_FALSE(sunIsDown(pastMidnight, 175));
  TEST_ASSERT_FALSE(sunIsDown(pastMidnight, 1439));

  SunTimes up = { SUN_UP_ALL_DAY, 0, 0 };
  SunTimes down = { SUN_DOWN_ALL_DAY, 0, 0 };
  TEST_ASSERT_FALSE(sunIsDown(up, 0));
  TEST_ASSERT_FALSE(sunIsDown(up, 720));
  TEST_ASSERT_TRUE(sunIsDown(down, 0));
  TEST_ASSERT_TRUE(sunIsDown(down, 720));
}

static void test_format_sun_times() {
  char buf[28];
  SunTimes sun = { SUN_RISES_AND_SETS, 391, 1072 };  // 06:31 and 17:52
  formatSunTimes(buf, sizeof(buf), sun, true);
  TEST_ASSERT_EQUAL_STRING("SUNRISE 06:31 SUNSET 17:52", buf);
  formatSunTimes(buf, sizeof(buf), sun, false);
  TEST_ASSERT_EQUAL_STRING("SUNRISE 06:31 SUNSET 05:52", buf);  // the leading 0 as on the clock

  SunTimes midnight = { SUN_RISES_AND_SETS, 720, 4 };  // 12:00 and 00:04
  formatSunTimes(buf, sizeof(buf), midnight, true);
  TEST_ASSERT_EQUAL_STRING("SUNRISE 12:00 SUNSET 00:04", buf);
  formatSunTimes(buf, sizeof(buf), midnight, false);
  TEST_ASSERT_EQUAL_STRING("SUNRISE 12:00 SUNSET 12:04", buf);

  SunTimes latest = { SUN_RISES_AND_SETS, 1439, 1439 };
  formatSunTimes(buf, sizeof(buf), latest, true);
  TEST_ASSERT_EQUAL_STRING("SUNRISE 23:59 SUNSET 23:59", buf);  // the longest text fits in 28

  SunTimes up = { SUN_UP_ALL_DAY, 0, 0 };
  SunTimes down = { SUN_DOWN_ALL_DAY, 0, 0 };
  formatSunTimes(buf, sizeof(buf), up, true);
  TEST_ASSERT_EQUAL_STRING("SUN UP ALL DAY", buf);
  formatSunTimes(buf, sizeof(buf), down, false);
  TEST_ASSERT_EQUAL_STRING("SUN DOWN ALL DAY", buf);
}

// ---------------------------------------------------------------------------
// Saved position
// ---------------------------------------------------------------------------

static void test_valid_position() {
  TEST_ASSERT_TRUE(validPosition(12.9716f, 77.5946f));
  TEST_ASSERT_TRUE(validPosition(-33.8688f, 151.2093f));
  TEST_ASSERT_TRUE(validPosition(90.0f, -180.0f));
  TEST_ASSERT_TRUE(validPosition(0.0f, 77.5f));  // on the equator
  TEST_ASSERT_FALSE(validPosition(0.0f, 0.0f));  // the GPS sends 0, 0 with no fix
  TEST_ASSERT_FALSE(validPosition(NAN, 77.5f));  // blank storage reads as NAN
  TEST_ASSERT_FALSE(validPosition(12.9f, NAN));
  TEST_ASSERT_FALSE(validPosition(90.1f, 0.5f));
  TEST_ASSERT_FALSE(validPosition(12.9f, 180.1f));
  TEST_ASSERT_FALSE(validPosition(-INFINITY, 0.5f));
}

static void test_moved_over_1_km() {
  const float lat = 12.9716f, lon = 77.5946f;
  TEST_ASSERT_FALSE(movedOver1Km(lat, lon, lat, lon));
  TEST_ASSERT_FALSE(movedOver1Km(lat, lon, lat + 0.0085f, lon));  // 945 m north
  TEST_ASSERT_TRUE(movedOver1Km(lat, lon, lat + 0.0095f, lon));   // 1056 m north
  TEST_ASSERT_TRUE(movedOver1Km(lat, lon, lat - 0.0095f, lon));
  TEST_ASSERT_FALSE(movedOver1Km(lat, lon, lat, lon + 0.0087f));  // 943 m east
  TEST_ASSERT_TRUE(movedOver1Km(lat, lon, lat, lon + 0.0097f));   // 1051 m east

  // At 60 degrees north a degree east is half as long: 0.017 degrees is 945 m
  TEST_ASSERT_FALSE(movedOver1Km(60.0f, 10.0f, 60.0f, 10.017f));
  TEST_ASSERT_TRUE(movedOver1Km(60.0f, 10.0f, 60.0f, 10.019f));
  TEST_ASSERT_TRUE(movedOver1Km(lat, lon, 51.5074f, -0.1278f));  // to London

  // GPS noise across the 180 degree line (Taveuni, Fiji) is a few metres, not a trip round the earth
  TEST_ASSERT_FALSE(movedOver1Km(-16.8f, 179.99998f, -16.8f, -179.99998f));
  TEST_ASSERT_FALSE(movedOver1Km(-16.8f, -179.99998f, -16.8f, 179.99998f));
  TEST_ASSERT_TRUE(movedOver1Km(-16.8f, 179.995f, -16.8f, -179.995f));  // 1065 m
}

// ---------------------------------------------------------------------------
// Light sensor
// ---------------------------------------------------------------------------

// Dark at 100, daylight at 700, brightness 5 to 10: one level is 120 counts
static LightSensor newSensor() { return LightSensor(100, 700, 5, 10); }

static uint8_t feed(LightSensor& sensor, uint16_t reading, int times) {
  uint8_t level = 0;
  for (int i = 0; i < times; i++) level = sensor.update(reading);
  return level;
}

static void test_light_sensor_first_reading_and_ends() {
  LightSensor dark = newSensor();
  TEST_ASSERT_EQUAL_UINT8(5, dark.update(0));
  LightSensor bright = newSensor();
  TEST_ASSERT_EQUAL_UINT8(10, bright.update(1023));
  LightSensor middle = newSensor();
  TEST_ASSERT_EQUAL_UINT8(8, middle.update(400));  // 2.5 levels up, rounded
  LightSensor tooHigh = newSensor();
  TEST_ASSERT_EQUAL_UINT8(10, tooHigh.update(5000));  // a bad reading is taken as 1023
}

static void test_light_sensor_follows_slowly() {
  LightSensor sensor = newSensor();
  feed(sensor, 700, 1);
  TEST_ASSERT_EQUAL_UINT8(10, feed(sensor, 100, 2));   // a hand passing over it (2 reads) does not dim
  TEST_ASSERT_EQUAL_UINT8(10, feed(sensor, 700, 30));
  TEST_ASSERT_EQUAL_UINT8(9, feed(sensor, 100, 3));    // a hand held over it dims a level at a time
  TEST_ASSERT_EQUAL_UINT8(5, feed(sensor, 100, 57));   // and all the way within 60 reads (12 s)
  TEST_ASSERT_EQUAL_UINT8(10, feed(sensor, 700, 60));  // and back
}

static void test_light_sensor_steps_one_level_at_a_time() {
  LightSensor sensor = newSensor();
  uint8_t shown = sensor.update(700);
  for (int i = 0; i < 60; i++) {
    uint8_t level = sensor.update(100);
    TEST_ASSERT_TRUE(level == shown || level == shown - 1);
    shown = level;
  }
  TEST_ASSERT_EQUAL_UINT8(5, shown);
}

static void test_light_sensor_holds_near_a_level_edge() {
  LightSensor sensor = newSensor();
  feed(sensor, 100, 1);
  TEST_ASSERT_EQUAL_UINT8(5, feed(sensor, 185, 100));  // 0.7 of a level up: still 5
  TEST_ASSERT_EQUAL_UINT8(6, feed(sensor, 190, 100));  // 3/4 of a level up: 6
  TEST_ASSERT_EQUAL_UINT8(6, feed(sensor, 160, 100));  // back to the middle between 5 and 6: stays 6
  TEST_ASSERT_EQUAL_UINT8(5, feed(sensor, 130, 100));  // 1/4 of a level up: 5

  // A reading that wobbles across the middle between 5 and 6 never changes the level
  for (int i = 0; i < 200; i++) {
    TEST_ASSERT_EQUAL_UINT8(5, sensor.update(i % 2 ? 140 : 180));
  }
}

static void test_light_sensor_settings_out_of_order() {
  LightSensor sameEnds(500, 500, 5, 10);  // bright not above dark: works as an on and off switch
  TEST_ASSERT_EQUAL_UINT8(5, sameEnds.update(400));
  TEST_ASSERT_EQUAL_UINT8(10, feed(sameEnds, 1023, 10));
  LightSensor oneLevel(100, 700, 7, 3);  // high below low: always low
  TEST_ASSERT_EQUAL_UINT8(7, oneLevel.update(1023));
  TEST_ASSERT_EQUAL_UINT8(7, oneLevel.update(0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sun_times_within_a_minute_of_noaa);
  RUN_TEST(test_no_sunset_in_summer_and_no_sunrise_in_winter);
  RUN_TEST(test_sun_is_down);
  RUN_TEST(test_format_sun_times);
  RUN_TEST(test_valid_position);
  RUN_TEST(test_moved_over_1_km);
  RUN_TEST(test_light_sensor_first_reading_and_ends);
  RUN_TEST(test_light_sensor_follows_slowly);
  RUN_TEST(test_light_sensor_steps_one_level_at_a_time);
  RUN_TEST(test_light_sensor_holds_near_a_level_edge);
  RUN_TEST(test_light_sensor_settings_out_of_order);
  return UNITY_END();
}
