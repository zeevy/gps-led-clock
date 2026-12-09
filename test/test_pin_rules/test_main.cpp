// Which pins the Hardware screen offers on each chip, and the checks on a new set.

#include <string.h>
#include <unity.h>

#include <initializer_list>

#include "PinRules.h"

void setUp() {}
void tearDown() {}

// Each env's own pins (platformio.ini, src/board.h and the variant's SPI pins), in
// PinRole order: DIN, CLK, CS, GPS, button, buzzer, light sensor
static const int8_t ESP32DEV[PIN_ROLES] = { 23, 18, 5, 16, 27, 25, 34 };
static const int8_t S2_MINI[PIN_ROLES] = { 11, 7, 12, 4, 5, 9, 3 };
static const int8_t S3[PIN_ROLES] = { 11, 12, 10, 6, 4, 5, 1 };
static const int8_t C3[PIN_ROLES] = { 6, 4, 7, 3, 9, 5, 1 };
static const int8_t C6[PIN_ROLES] = { 19, 21, 18, 2, 9, 20, 1 };
static const int8_t D1_MINI[PIN_ROLES] = { 13, 14, 15, 4, 0, 5, 17 };  // 17 is A0

struct Board {
  PinChip chip;
  const int8_t* defaults;
};

static const Board BOARDS[] = {
  { CHIP_ESP32, ESP32DEV }, { CHIP_ESP32S2, S2_MINI }, { CHIP_ESP32S3, S3 },
  { CHIP_ESP32C3, C3 },     { CHIP_ESP32C6, C6 },      { CHIP_ESP8266, D1_MINI },
};

static bool allowedForAnyJob(PinChip chip, int8_t pin, const int8_t* defaults) {
  for (uint8_t role = 0; role < PIN_ROLES; role++) {
    if (pinAllowed(chip, (PinRole)role, pin, defaults)) return true;
  }
  return false;
}

static void test_every_board_s_own_pins_pass() {
  for (const Board& board : BOARDS) {
    PinRole role, other;
    TEST_ASSERT_EQUAL_UINT8(PINS_OK, pinsCheck(board.chip, board.defaults, board.defaults, &role, &other));
  }
}

static void test_flash_usb_and_serial_pins_are_never_offered() {
  const int8_t esp32[] = { 1, 3, 6, 7, 8, 9, 10, 11 };
  for (int8_t pin : esp32) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32, pin, ESP32DEV));
  const int8_t s2[] = { 19, 20, 26, 27, 28, 29, 30, 31, 32, 43, 44 };
  for (int8_t pin : s2) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32S2, pin, S2_MINI));
  const int8_t s3[] = { 19, 20, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 43, 44 };
  for (int8_t pin : s3) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32S3, pin, S3));
  const int8_t c3[] = { 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
  for (int8_t pin : c3) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32C3, pin, C3));
  const int8_t c6[] = { 12, 13, 16, 17, 24, 25, 26, 27, 28, 29, 30 };
  for (int8_t pin : c6) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32C6, pin, C6));
  const int8_t d1[] = { 1, 3, 6, 7, 8, 9, 10, 11, 12 };
  for (int8_t pin : d1) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP8266, pin, D1_MINI));
}

static void test_strap_and_led_pins_only_where_they_are_safe() {
  // Classic ESP32: 2, 12 and 15 never. 0 only for the button, 5 only as the board's CS.
  for (int8_t pin : { 2, 12, 15 }) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32, pin, ESP32DEV));
  TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32, ROLE_BUTTON, 0, ESP32DEV));
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32, ROLE_BUZZER, 0, ESP32DEV));
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32, ROLE_GPS, 0, ESP32DEV));
  TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32, ROLE_CS, 5, ESP32DEV));
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32, ROLE_BUZZER, 5, ESP32DEV));
  // S3: 3, 45 and 46 are strap pins, 38 and 48 the LED
  for (int8_t pin : { 3, 38, 45, 46, 48 }) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32S3, pin, S3));
  // C3 and C6: 9 is the boot button, so it is the button only. 8 is the LED.
  TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32C3, ROLE_BUTTON, 9, C3));
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32C3, ROLE_BUZZER, 9, C3));
  for (int8_t pin : { 2, 8 }) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32C3, pin, C3));
  for (int8_t pin : { 4, 5, 8, 15 }) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32C6, pin, C6));
  // S2 mini: 0, 45 and 46 strap pins, 15 the LED
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32S2, ROLE_CS, 0, S2_MINI));
  for (int8_t pin : { 15, 45, 46 }) TEST_ASSERT_FALSE(allowedForAnyJob(CHIP_ESP32S2, pin, S2_MINI));
}

static void test_light_sensor_only_on_adc1() {
  TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32, ROLE_LDR, 32, ESP32DEV));
  TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32, ROLE_LDR, 39, ESP32DEV));
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32, ROLE_LDR, 25, ESP32DEV));  // ADC2
  TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32S3, ROLE_LDR, 10, S3));
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32S3, ROLE_LDR, 11, S3));     // ADC2
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32C3, ROLE_LDR, 5, C3));      // ADC2
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32C6, ROLE_LDR, 7, C6));      // not an ADC pin
  TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32C6, ROLE_LDR, 6, C6));
}

static void test_classic_esp32_input_only_pins_are_for_the_light_sensor() {
  for (int8_t pin : { 34, 35, 36, 39 }) {
    TEST_ASSERT_TRUE(pinAllowed(CHIP_ESP32, ROLE_LDR, pin, ESP32DEV));
    TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32, ROLE_GPS, pin, ESP32DEV));     // no pull-up
    TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32, ROLE_BUTTON, pin, ESP32DEV));  // no pull-up
    TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32, ROLE_BUZZER, pin, ESP32DEV));  // not an output
  }
}

static void expectOptions(PinChip chip, PinRole role, const int8_t* defaults, const int8_t* want, size_t count) {
  int8_t got[PIN_OPTIONS_MAX];
  TEST_ASSERT_EQUAL_UINT32(count, pinOptions(chip, role, defaults, got, PIN_OPTIONS_MAX));
  TEST_ASSERT_EQUAL_INT8_ARRAY(want, got, count);
}

static void test_d1_mini_options() {
  const int8_t din[] = { 13 }, clk[] = { 14 }, ldr[] = { 17 };
  expectOptions(CHIP_ESP8266, ROLE_DIN, D1_MINI, din, 1);
  expectOptions(CHIP_ESP8266, ROLE_CLK, D1_MINI, clk, 1);
  expectOptions(CHIP_ESP8266, ROLE_LDR, D1_MINI, ldr, 1);
  const int8_t out[] = { 4, 5, 15, 16 };
  expectOptions(CHIP_ESP8266, ROLE_CS, D1_MINI, out, 4);
  expectOptions(CHIP_ESP8266, ROLE_BUZZER, D1_MINI, out, 4);
  const int8_t gps[] = { 4, 5 };
  expectOptions(CHIP_ESP8266, ROLE_GPS, D1_MINI, gps, 2);
  const int8_t button[] = { 0, 2, 4, 5 };
  expectOptions(CHIP_ESP8266, ROLE_BUTTON, D1_MINI, button, 4);
}

static void test_c3_options_hold_the_board_pins() {
  const int8_t out[] = { 0, 1, 3, 4, 5, 6, 7, 10 };
  expectOptions(CHIP_ESP32C3, ROLE_DIN, C3, out, 8);
  const int8_t button[] = { 0, 1, 3, 4, 5, 6, 7, 9, 10 };
  expectOptions(CHIP_ESP32C3, ROLE_BUTTON, C3, button, 9);
  const int8_t ldr[] = { 0, 1, 3, 4 };
  expectOptions(CHIP_ESP32C3, ROLE_LDR, C3, ldr, 4);
  int8_t few[3];
  TEST_ASSERT_EQUAL_UINT32(3, pinOptions(CHIP_ESP32C3, ROLE_DIN, C3, few, 3));  // never past max
}

static void test_check_names_the_job() {
  int8_t pins[PIN_ROLES];
  memcpy(pins, S3, sizeof(pins));
  PinRole role = PIN_ROLES, other = PIN_ROLES;
  pins[ROLE_LDR] = 11;  // ADC2
  TEST_ASSERT_EQUAL_UINT8(PINS_NOT_ALLOWED, pinsCheck(CHIP_ESP32S3, pins, S3, &role, &other));
  TEST_ASSERT_EQUAL_UINT8(ROLE_LDR, role);

  memcpy(pins, S3, sizeof(pins));
  pins[ROLE_BUZZER] = 6;  // the GPS pin
  TEST_ASSERT_EQUAL_UINT8(PINS_TWICE, pinsCheck(CHIP_ESP32S3, pins, S3, &role, &other));
  TEST_ASSERT_EQUAL_UINT8(ROLE_GPS, role);
  TEST_ASSERT_EQUAL_UINT8(ROLE_BUZZER, other);

  memcpy(pins, S3, sizeof(pins));
  pins[ROLE_DIN] = 12;  // moved onto CLK, and CLK moved away
  pins[ROLE_CLK] = 13;
  TEST_ASSERT_EQUAL_UINT8(PINS_OK, pinsCheck(CHIP_ESP32S3, pins, S3, &role, &other));
  pins[ROLE_CS] = -1;
  TEST_ASSERT_EQUAL_UINT8(PINS_NOT_ALLOWED, pinsCheck(CHIP_ESP32S3, pins, S3, &role, &other));
  TEST_ASSERT_EQUAL_UINT8(ROLE_CS, role);
}

static void test_pins_in_use() {
  int8_t out[PIN_ROLES];
  const int8_t none[PIN_ROLES] = { -1, -1, -1, -1, -1, -1, -1 };
  pinsInUse(CHIP_ESP32S3, none, S3, out);
  TEST_ASSERT_EQUAL_INT8_ARRAY(S3, out, PIN_ROLES);

  const int8_t some[PIN_ROLES] = { 15, 16, -1, 7, -1, 33, 2 };  // 33 is octal PSRAM: not allowed
  pinsInUse(CHIP_ESP32S3, some, S3, out);
  const int8_t want[PIN_ROLES] = { 15, 16, 10, 7, 4, 5, 2 };
  TEST_ASSERT_EQUAL_INT8_ARRAY(want, out, PIN_ROLES);

  // Two jobs on one pin, for example after the board's own pin changed in a new
  // release: all 7 are the board's own
  const int8_t clash[PIN_ROLES] = { -1, -1, -1, -1, 5, -1, -1 };  // the button on the buzzer pin
  pinsInUse(CHIP_ESP32S3, clash, S3, out);
  TEST_ASSERT_EQUAL_INT8_ARRAY(S3, out, PIN_ROLES);
}

static void test_pins_to_save() {
  const int8_t chosen[PIN_ROLES] = { 11, 13, 10, 6, 15, 5, 1 };
  int8_t saved[PIN_ROLES];
  pinsToSave(chosen, S3, saved);
  const int8_t want[PIN_ROLES] = { -1, 13, -1, -1, 15, -1, -1 };
  TEST_ASSERT_EQUAL_INT8_ARRAY(want, saved, PIN_ROLES);
}

static void test_names() {
  TEST_ASSERT_EQUAL_STRING("din", pinRoleKey(ROLE_DIN));
  TEST_ASSERT_EQUAL_STRING("gps", pinRoleKey(ROLE_GPS));
  TEST_ASSERT_EQUAL_STRING("ldr", pinRoleKey(ROLE_LDR));
  TEST_ASSERT_EQUAL_STRING("Matrix CS", pinRoleName(ROLE_CS));
  TEST_ASSERT_EQUAL_STRING("Light sensor", pinRoleName(ROLE_LDR));
  TEST_ASSERT_EQUAL_STRING("", pinRoleKey(PIN_ROLES));
  TEST_ASSERT_FALSE(pinAllowed(CHIP_ESP32S3, PIN_ROLES, 1, S3));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_board_s_own_pins_pass);
  RUN_TEST(test_flash_usb_and_serial_pins_are_never_offered);
  RUN_TEST(test_strap_and_led_pins_only_where_they_are_safe);
  RUN_TEST(test_light_sensor_only_on_adc1);
  RUN_TEST(test_classic_esp32_input_only_pins_are_for_the_light_sensor);
  RUN_TEST(test_d1_mini_options);
  RUN_TEST(test_c3_options_hold_the_board_pins);
  RUN_TEST(test_check_names_the_job);
  RUN_TEST(test_pins_in_use);
  RUN_TEST(test_pins_to_save);
  RUN_TEST(test_names);
  return UNITY_END();
}
