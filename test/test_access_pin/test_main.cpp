// Unit tests for the web UI PIN in lib/WifiLogic/AccessPin: the PIN text and the
// lock after wrong tries. They run on the PC: pio test -e native

#include <stdint.h>
#include <unity.h>

#include "AccessPin.h"

void setUp() {}
void tearDown() {}

static void test_pin_format_and_parse() {
  char text[ACCESS_PIN_DIGITS + 1];
  accessPinFormat(4217, text);
  TEST_ASSERT_EQUAL_STRING("004217", text);
  accessPinFormat(999999, text);
  TEST_ASSERT_EQUAL_STRING("999999", text);
  uint32_t pin = 1;
  TEST_ASSERT_TRUE(accessPinParse("000000", &pin));
  TEST_ASSERT_EQUAL_UINT32(0, pin);
  TEST_ASSERT_TRUE(accessPinParse("482913", &pin));
  TEST_ASSERT_EQUAL_UINT32(482913, pin);
  TEST_ASSERT_FALSE(accessPinParse("48291", &pin));
  TEST_ASSERT_FALSE(accessPinParse("4829130", &pin));
  TEST_ASSERT_FALSE(accessPinParse("48a913", &pin));
  TEST_ASSERT_FALSE(accessPinParse("", &pin));
  TEST_ASSERT_FALSE(accessPinParse(nullptr, &pin));
  TEST_ASSERT_EQUAL_UINT32(234567, accessPinFromRandom(1234567));
}

static void test_pin_gate_locks_after_5_wrong_tries() {
  AccessPinGate gate;
  uint32_t now = 0xFFFFF000UL;  // the lock runs across the millis() wrap
  for (int i = 0; i < 4; i++) TEST_ASSERT_FALSE(gate.check(111111, 222222, now));
  TEST_ASSERT_FALSE(gate.isLocked(now));
  TEST_ASSERT_TRUE(gate.check(111111, 111111, now));  // a right one clears the count
  for (int i = 0; i < 5; i++) TEST_ASSERT_FALSE(gate.check(111111, 222222, now));
  TEST_ASSERT_TRUE(gate.isLocked(now));
  TEST_ASSERT_EQUAL_UINT32(60000, gate.retryAfterMs(now));
  TEST_ASSERT_FALSE(gate.check(111111, 111111, now + 59999));  // locked: even the right PIN
  TEST_ASSERT_EQUAL_UINT32(1, gate.retryAfterMs(now + 59999));
  TEST_ASSERT_FALSE(gate.isLocked(now + 60000));
  TEST_ASSERT_EQUAL_UINT32(0, gate.retryAfterMs(now + 60000));
  TEST_ASSERT_FALSE(gate.check(111111, 222222, now + 60000));  // a clean count after the lock
  TEST_ASSERT_FALSE(gate.isLocked(now + 60000));
  TEST_ASSERT_TRUE(gate.check(111111, 111111, now + 60001));
}

static void test_pin_gate_lock_does_not_come_back_weeks_later() {
  AccessPinGate gate;
  uint32_t now = 1000;
  for (int i = 0; i < 5; i++) gate.check(111111, 222222, now);
  TEST_ASSERT_TRUE(gate.isLocked(now));
  // Nobody tries again for 25 days, past the point where a signed compare turns over
  uint32_t later = now + 0x80000000UL + 5000;
  TEST_ASSERT_FALSE(gate.isLocked(later));
  TEST_ASSERT_EQUAL_UINT32(0, gate.retryAfterMs(later));
  TEST_ASSERT_TRUE(gate.check(111111, 111111, later));
}

static void test_pin_gate_lock_doubles_up_to_an_hour() {
  AccessPinGate gate;
  uint32_t now = 1000;
  const uint32_t expected[] = { 60000, 120000, 240000, 480000, 960000, 1920000, 3600000, 3600000 };
  for (uint32_t lockMs : expected) {
    for (int i = 0; i < 5; i++) gate.check(111111, 222222, now);
    TEST_ASSERT_TRUE(gate.isLocked(now));
    TEST_ASSERT_EQUAL_UINT32(lockMs, gate.retryAfterMs(now));
    now += lockMs;
  }
  TEST_ASSERT_TRUE(gate.check(111111, 111111, now));  // a right PIN starts again at 1 minute
  for (int i = 0; i < 5; i++) gate.check(111111, 222222, now);
  TEST_ASSERT_EQUAL_UINT32(60000, gate.retryAfterMs(now));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pin_format_and_parse);
  RUN_TEST(test_pin_gate_locks_after_5_wrong_tries);
  RUN_TEST(test_pin_gate_lock_doubles_up_to_an_hour);
  RUN_TEST(test_pin_gate_lock_does_not_come_back_weeks_later);
  return UNITY_END();
}
