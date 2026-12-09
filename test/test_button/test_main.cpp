// Unit tests for the button in lib/ClockLogic/Button: debounce, press length and
// the held events. They run on the PC: pio test -e native

#include <unity.h>

#include "Button.h"

void setUp() {}
void tearDown() {}

// Holds the button for holdMs from downMs, in steps of 10 ms, and returns the
// event when it is let go. Checks the HELD events on the way.
static ButtonEvent pressFor(Button& button, uint32_t downMs, uint32_t holdMs, uint8_t expectedHeld) {
  uint8_t held = 0;
  uint32_t elapsed = 0;
  for (; elapsed < holdMs; elapsed += 10) {
    ButtonEvent event = button.update(true, downMs + elapsed);
    if (event == BUTTON_HELD_2S || event == BUTTON_HELD_5S || event == BUTTON_HELD_10S) held++;
  }
  TEST_ASSERT_EQUAL_UINT8(expectedHeld, held);
  for (;; elapsed += 10) {
    ButtonEvent event = button.update(false, downMs + elapsed);
    if (event != BUTTON_NONE || !button.isDown()) return event;
  }
}

static void test_button_debounce() {
  Button button;
  // Bounces for 20 ms: no press yet
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 0));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(false, 5));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 10));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(false, 15));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 20));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 49));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_DOWN, button.update(true, 50));   // steady for 30 ms
  TEST_ASSERT_TRUE(button.isDown());
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 60));
}

static void test_button_presses_by_length() {
  Button button;
  TEST_ASSERT_EQUAL_UINT8(BUTTON_SHORT_PRESS, pressFor(button, 0, 500, 0));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, pressFor(button, 10000, 1500, 0));   // 1 to 2 s does nothing
  TEST_ASSERT_FALSE(button.isDown());
  TEST_ASSERT_EQUAL_UINT8(BUTTON_HOLD_2S, pressFor(button, 20000, 3000, 1));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_HOLD_5S, pressFor(button, 30000, 6000, 2));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_HOLD_10S, pressFor(button, 40000, 12000, 3));
}

static void test_button_held_events_come_at_2_5_and_10_s() {
  Button button;
  button.update(true, 0);
  TEST_ASSERT_EQUAL_UINT8(BUTTON_DOWN, button.update(true, 30));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 2029));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_HELD_2S, button.update(true, 2030));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 2040));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_HELD_5S, button.update(true, 5030));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_HELD_10S, button.update(true, 10030));
  TEST_ASSERT_EQUAL_UINT8(BUTTON_NONE, button.update(true, 20000));
}

static void test_button_across_the_millis_wrap() {
  Button button;
  TEST_ASSERT_EQUAL_UINT8(BUTTON_SHORT_PRESS, pressFor(button, 0xFFFFFF00UL, 500, 0));   // let go after the wrap
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_button_debounce);
  RUN_TEST(test_button_presses_by_length);
  RUN_TEST(test_button_held_events_come_at_2_5_and_10_s);
  RUN_TEST(test_button_across_the_millis_wrap);
  return UNITY_END();
}
