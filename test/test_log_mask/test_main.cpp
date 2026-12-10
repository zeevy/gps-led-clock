// Unit tests for the mask that hides the web PIN and the hotspot password in the serial
// log, in lib/WifiLogic/LogMask. They run on the PC: pio test -e native

#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "AccessPin.h"
#include "LogMask.h"
#include "WifiJoin.h"

void setUp() {}
void tearDown() {}

static char printed[200];
static size_t printedLength = 0;

/** Prints the way the clock does: one '*' for each hidden byte */
static void print(const char* piece, size_t length, bool hide) {
  for (size_t i = 0; i < length && printedLength + 1 < sizeof(printed); i++) {
    printed[printedLength++] = hide ? '*' : piece[i];
  }
  printed[printedLength] = '\0';
}

static const char* masked(const char* text) {
  printedLength = 0;
  printed[0] = '\0';
  maskSecrets(text, print);
  return printed;
}

static void test_pin_and_password_digits_become_stars() {
  TEST_ASSERT_EQUAL_STRING("WIFI OK 192.168.1.5 PIN ******", masked("WIFI OK 192.168.1.5 PIN 004217"));
  TEST_ASSERT_EQUAL_STRING("WIFI SETUP GPS-CLOCK-0298 PASSWORD ********",
                           masked("WIFI SETUP GPS-CLOCK-0298 PASSWORD 12345678"));
  TEST_ASSERT_EQUAL_STRING("PIN ******", masked("PIN 000001"));  // the word at the start
}

static void test_text_without_a_secret_stays_the_same() {
  TEST_ASSERT_EQUAL_STRING("", masked(""));
  TEST_ASSERT_EQUAL_STRING("WIFI OK 10.0.0.2", masked("WIFI OK 10.0.0.2"));
  TEST_ASSERT_EQUAL_STRING("PIN", masked("PIN"));
  TEST_ASSERT_EQUAL_STRING("x.local 1.2.3.4 PIN ", masked("x.local 1.2.3.4 PIN "));  // no digits
}

static void test_word_inside_another_word_is_not_a_secret() {
  TEST_ASSERT_EQUAL_STRING("SPIN 1234", masked("SPIN 1234"));
  TEST_ASSERT_EQUAL_STRING("XPASSWORD 1", masked("XPASSWORD 1"));
  TEST_ASSERT_EQUAL_STRING("PIN-1234", masked("PIN-1234"));
}

static void test_stars_stop_at_the_first_letter() {
  TEST_ASSERT_EQUAL_STRING("PIN **ab34", masked("PIN 12ab34"));
  TEST_ASSERT_EQUAL_STRING("PIN ** PASSWORD ***", masked("PIN 12 PASSWORD 345"));
  TEST_ASSERT_EQUAL_STRING("PIN PIN *", masked("PIN PIN 1"));
}

static void test_every_text_with_a_secret_is_masked() {
  char pin[ACCESS_PIN_DIGITS + 1];
  accessPinFormat(4217, pin);
  char password[16];
  formatHotspotPassword(password, sizeof(password), 0x12345678UL);
  char text[96];

  snprintf(text, sizeof(text), SECRET_TEXT_HOTSPOT, "GPS-CLOCK-0298", password);
  TEST_ASSERT_NULL(strstr(masked(text), password));
  TEST_ASSERT_NOT_NULL(strstr(printed, "GPS-CLOCK-0298"));

  snprintf(text, sizeof(text), "WIFI OK %s" SECRET_TEXT_PIN, "192.168.4.52", pin);
  TEST_ASSERT_EQUAL_STRING("WIFI OK 192.168.4.52 PIN ******", masked(text));

  snprintf(text, sizeof(text), SECRET_TEXT_STATUS, "gps-clock-0298", "192.168.4.52", pin);
  TEST_ASSERT_EQUAL_STRING("gps-clock-0298.local 192.168.4.52 PIN ******", masked(text));

  snprintf(text, sizeof(text), SECRET_TEXT_START_PIN, pin);
  TEST_ASSERT_EQUAL_STRING("WEB PIN ******", masked(text));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pin_and_password_digits_become_stars);
  RUN_TEST(test_text_without_a_secret_stays_the_same);
  RUN_TEST(test_word_inside_another_word_is_not_a_secret);
  RUN_TEST(test_stars_stop_at_the_first_letter);
  RUN_TEST(test_every_text_with_a_secret_is_masked);
  return UNITY_END();
}
