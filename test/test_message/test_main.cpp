// Unit tests for the message from the web UI in lib/WifiLogic/Message: when it
// scrolls and beeps, and the text the font can show. They run on the PC: pio test -e native

#include <unity.h>

#include "Message.h"

void setUp() {}
void tearDown() {}

// One whole scroll that starts at startMs and ends at endMs
static void scroll(Message& message, uint32_t startMs, uint32_t endMs, bool* beep) {
  TEST_ASSERT_TRUE(message.due(startMs));
  uint8_t id = message.started(beep);
  message.ended(id, false, endMs);
}

static void test_message_scrolls_once_with_one_beep() {
  Message message;
  TEST_ASSERT_FALSE(message.showing());
  TEST_ASSERT_FALSE(message.due(0));
  message.show("TEA IS READY", 0, 1000);
  TEST_ASSERT_TRUE(message.showing());
  TEST_ASSERT_EQUAL_STRING("TEA IS READY", message.text());
  TEST_ASSERT_EQUAL_UINT16(0, message.secondsLeft(1000));
  bool beep = false;
  scroll(message, 1000, 4000, &beep);
  TEST_ASSERT_TRUE(beep);
  TEST_ASSERT_FALSE(message.showing());  // once is done
}

static void test_message_repeats_with_the_gap_until_its_minutes_pass() {
  Message message;
  message.show("TEA", 1, 0);
  TEST_ASSERT_EQUAL_UINT16(60, message.secondsLeft(0));
  TEST_ASSERT_EQUAL_UINT16(59, message.secondsLeft(1500));  // 58.5 s, rounded up
  bool beep = false;
  scroll(message, 0, 3000, &beep);
  TEST_ASSERT_TRUE(beep);
  TEST_ASSERT_TRUE(message.showing());
  TEST_ASSERT_FALSE(message.due(3000 + MESSAGE_GAP_MS - 1));  // the time shows in between
  scroll(message, 3000 + MESSAGE_GAP_MS, 11000, &beep);
  TEST_ASSERT_FALSE(beep);  // one beep only
  // The last scroll is the one that ends after the minute
  scroll(message, 57000, 59999, &beep);
  TEST_ASSERT_TRUE(message.showing());
  scroll(message, 65000, 68000, &beep);
  TEST_ASSERT_FALSE(message.showing());
  TEST_ASSERT_EQUAL_UINT16(0, message.secondsLeft(68000));
}

static void test_message_cut_by_an_alarm_scrolls_again() {
  Message message;
  message.show("TEA", 0, 0);
  bool beep = false;
  uint8_t id = message.started(&beep);
  message.ended(id, true, 2000);  // an alarm started during the scroll
  TEST_ASSERT_TRUE(message.showing());
  TEST_ASSERT_TRUE(message.due(2001));  // at once, when the alarm lets it
  message.started(&beep);
  TEST_ASSERT_FALSE(beep);  // no second beep
  message.ended(id, false, 5000);
  TEST_ASSERT_FALSE(message.showing());
}

static void test_message_replaced_or_stopped_during_its_scroll() {
  Message message;
  message.show("OLD", 5, 0);
  bool beep = false;
  uint8_t id = message.started(&beep);
  message.show("NEW", 0, 1000);  // from the web UI while OLD scrolls
  message.ended(id, true, 1500);  // the end of OLD's scroll changes nothing for NEW
  TEST_ASSERT_EQUAL_STRING("NEW", message.text());
  TEST_ASSERT_TRUE(message.due(1500));
  scroll(message, 1500, 3000, &beep);
  TEST_ASSERT_TRUE(beep);  // a new message beeps again
  TEST_ASSERT_FALSE(message.showing());

  message.show("STOP ME", 10, 0);
  id = message.started(&beep);
  message.stop();
  message.ended(id, true, 1000);
  TEST_ASSERT_FALSE(message.showing());
  TEST_ASSERT_FALSE(message.due(10000));
}

static void test_message_keeps_32_characters() {
  Message message;
  message.show("123456789012345678901234567890123", 0, 0);
  TEST_ASSERT_EQUAL_STRING("12345678901234567890123456789012", message.text());
}

static void test_message_across_the_millis_wrap() {
  Message message;
  uint32_t start = 0xFFFFF000UL;
  message.show("TEA", 1, start);
  bool beep = false;
  scroll(message, start, start + 3000, &beep);
  TEST_ASSERT_FALSE(message.due(start + 3000 + MESSAGE_GAP_MS - 1));
  TEST_ASSERT_TRUE(message.due(start + 3000 + MESSAGE_GAP_MS));
  TEST_ASSERT_EQUAL_UINT16(57, message.secondsLeft(start + 3000));
}

static void test_font_safe_text() {
  char out[33];
  TEST_ASSERT_EQUAL_UINT32(11, fontSafeText(out, sizeof(out), "Hello World"));
  TEST_ASSERT_EQUAL_STRING("Hello World", out);
  // Curly quotes, an en dash and the ellipsis from a phone keyboard
  fontSafeText(out, sizeof(out), "\xE2\x80\x9CHi\xE2\x80\x9D \xE2\x80\x93 it\xE2\x80\x99s\xE2\x80\xA6");
  TEST_ASSERT_EQUAL_STRING("\"Hi\" - it's...", out);
  // An emoji, a tab, an e with an accent and a broken byte are dropped
  fontSafeText(out, sizeof(out), "A\xF0\x9F\x98\x80" "B\tC\xC3\xA9" "D\xC3");
  TEST_ASSERT_EQUAL_STRING("ABCD", out);
  // Too long: cut short, and the whole length is given
  char small[5];
  TEST_ASSERT_EQUAL_UINT32(6, fontSafeText(small, sizeof(small), "ABCDEF"));
  TEST_ASSERT_EQUAL_STRING("ABCD", small);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_message_scrolls_once_with_one_beep);
  RUN_TEST(test_message_repeats_with_the_gap_until_its_minutes_pass);
  RUN_TEST(test_message_cut_by_an_alarm_scrolls_again);
  RUN_TEST(test_message_replaced_or_stopped_during_its_scroll);
  RUN_TEST(test_message_keeps_32_characters);
  RUN_TEST(test_message_across_the_millis_wrap);
  RUN_TEST(test_font_safe_text);
  return UNITY_END();
}
