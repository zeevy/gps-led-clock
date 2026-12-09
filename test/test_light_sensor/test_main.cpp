// Unit tests for the light sensor in lib/ClockLogic/LightSensor. They run on the PC: pio test -e native

#include <unity.h>

#include "LightSensor.h"

void setUp() {}
void tearDown() {}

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

static void test_light_sensor_new_range() {
  LightSensor sensor(100, 700, 5, 10);
  TEST_ASSERT_EQUAL_UINT8(10, sensor.update(1023));  // daylight: the highest
  sensor.setRange(0, 15);
  TEST_ASSERT_EQUAL_UINT8(15, sensor.update(1023));  // the same light on the new scale
  sensor.setRange(3, 2);                              // high under low: both low
  TEST_ASSERT_EQUAL_UINT8(3, sensor.update(1023));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_light_sensor_first_reading_and_ends);
  RUN_TEST(test_light_sensor_follows_slowly);
  RUN_TEST(test_light_sensor_steps_one_level_at_a_time);
  RUN_TEST(test_light_sensor_holds_near_a_level_edge);
  RUN_TEST(test_light_sensor_settings_out_of_order);
  RUN_TEST(test_light_sensor_new_range);
  return UNITY_END();
}
