// Unit tests for the fixed text helpers in lib/WifiLogic/FlashText: compare, copy cut to
// fit and format. On the PC an F() text is a plain text, so these check the logic. The
// D1 mini reads the same texts from flash with the _P calls.
// They run on the PC: pio test -e native

#include <string.h>
#include <unity.h>

#include "FlashText.h"

void setUp() {}
void tearDown() {}

static void test_same_text_needs_the_whole_text() {
  TEST_ASSERT_TRUE(sameText("zone", F("zone")));
  TEST_ASSERT_TRUE(sameText("", F("")));
  TEST_ASSERT_FALSE(sameText("zon", F("zone")));   // shorter
  TEST_ASSERT_FALSE(sameText("zones", F("zone")));  // longer
  TEST_ASSERT_FALSE(sameText("Zone", F("zone")));   // case counts
}

static void test_copy_text_cuts_to_fit_and_always_ends() {
  char out[8];
  memset(out, 'x', sizeof(out));
  copyText(out, sizeof(out), F("short"));
  TEST_ASSERT_EQUAL_STRING("short", out);

  memset(out, 'x', sizeof(out));
  copyText(out, sizeof(out), F("a text longer than eight"));
  TEST_ASSERT_EQUAL_STRING("a text ", out);  // 7 characters and the end

  char one[1] = { 'x' };
  copyText(one, sizeof(one), F("abc"));
  TEST_ASSERT_EQUAL_CHAR('\0', one[0]);

  char none[2] = { 'x', 'y' };
  copyText(none, 0, F("abc"));  // no room: nothing written
  TEST_ASSERT_EQUAL_CHAR('x', none[0]);
}

static void test_format_text_works_like_snprintf() {
  char out[24];
  TEST_ASSERT_EQUAL_INT(14, formatText(out, sizeof(out), "gps-clock-%02x%02x", 0x1a, 0x2b));
  TEST_ASSERT_EQUAL_STRING("gps-clock-1a2b", out);
  TEST_ASSERT_EQUAL_INT(8, formatText(out, 6, "%s=%d", "name", 123));  // the full length, cut to 5
  TEST_ASSERT_EQUAL_STRING("name=", out);
  formatText(out, sizeof(out), "no values");
  TEST_ASSERT_EQUAL_STRING("no values", out);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_same_text_needs_the_whole_text);
  RUN_TEST(test_copy_text_cuts_to_fit_and_always_ends);
  RUN_TEST(test_format_text_works_like_snprintf);
  return UNITY_END();
}
