// Unit tests for the rule table in lib/ClockLogic/Rules: which sound and screen wins,
// and what each button press does. They run on the PC: pio test -e native

#include <unity.h>

#include "Button.h"
#include "Rules.h"
#include "Sound.h"

void setUp() {}
void tearDown() {}

static void test_rules_who_wins() {
  EventState s;
  TEST_ASSERT_EQUAL_UINT8(SHOW_CLOCK, rulesFor(s, BUTTON_NONE).show);
  s.infoDue = true;
  TEST_ASSERT_EQUAL_UINT8(SHOW_INFO, rulesFor(s, BUTTON_NONE).show);
  s.messageShowing = true;
  TEST_ASSERT_EQUAL_UINT8(SHOW_MESSAGE, rulesFor(s, BUTTON_NONE).show);
  s.reminderDue = true;
  TEST_ASSERT_EQUAL_UINT8(SHOW_REMINDER, rulesFor(s, BUTTON_NONE).show);
  s.alarmRinging = true;
  TEST_ASSERT_EQUAL_UINT8(SHOW_ALARM, rulesFor(s, BUTTON_NONE).show);
}

static void test_rules_chime_waits_for_other_sounds() {
  EventState s;
  s.chimeDue = true;
  TEST_ASSERT_TRUE(rulesFor(s, BUTTON_NONE).playChime);
  s.alarmSnoozed = true;   // a snoozed alarm is quiet
  TEST_ASSERT_TRUE(rulesFor(s, BUTTON_NONE).playChime);

  EventState ringing;
  ringing.chimeDue = ringing.alarmRinging = true;
  TEST_ASSERT_FALSE(rulesFor(ringing, BUTTON_NONE).playChime);
  EventState reminder;
  reminder.chimeDue = reminder.reminderDue = true;
  TEST_ASSERT_FALSE(rulesFor(reminder, BUTTON_NONE).playChime);
  EventState message;
  message.chimeDue = message.messageShowing = true;
  TEST_ASSERT_FALSE(rulesFor(message, BUTTON_NONE).playChime);
}

static void test_rules_short_press_acts_on_the_first_match() {
  EventState s;
  TEST_ASSERT_EQUAL_UINT8(ACTION_SCROLL_INFO, rulesFor(s, BUTTON_SHORT_PRESS).action);
  s.remindersToday = true;
  TEST_ASSERT_EQUAL_UINT8(ACTION_CLEAR_REMINDERS, rulesFor(s, BUTTON_SHORT_PRESS).action);
  s.messageShowing = true;
  TEST_ASSERT_EQUAL_UINT8(ACTION_STOP_MESSAGE, rulesFor(s, BUTTON_SHORT_PRESS).action);
  s.alarmSnoozed = true;
  TEST_ASSERT_EQUAL_UINT8(ACTION_SHOW_SNOOZE, rulesFor(s, BUTTON_SHORT_PRESS).action);
  s.alarmRinging = true;
  TEST_ASSERT_EQUAL_UINT8(ACTION_SNOOZE_ALARM, rulesFor(s, BUTTON_SHORT_PRESS).action);
}

static void test_rules_holds() {
  EventState idle;
  TEST_ASSERT_EQUAL_UINT8(ACTION_NONE, rulesFor(idle, BUTTON_HOLD_2S).action);
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, rulesFor(idle, BUTTON_HELD_2S).holdSound);   // no beep when letting go does nothing
  TEST_ASSERT_EQUAL_UINT8(ACTION_NONE, rulesFor(idle, BUTTON_HOLD_5S).action);
  TEST_ASSERT_EQUAL_UINT8(ACTION_NONE, rulesFor(idle, BUTTON_HOLD_10S).action);
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, rulesFor(idle, BUTTON_HELD_5S).holdSound);

  EventState ringing;
  ringing.alarmRinging = true;
  TEST_ASSERT_EQUAL_UINT8(ACTION_STOP_ALARM, rulesFor(ringing, BUTTON_HOLD_2S).action);
  TEST_ASSERT_EQUAL_UINT8(SOUND_BEEP, rulesFor(ringing, BUTTON_HELD_2S).holdSound);
  EventState snoozed;
  snoozed.alarmSnoozed = true;
  TEST_ASSERT_EQUAL_UINT8(ACTION_STOP_ALARM, rulesFor(snoozed, BUTTON_HOLD_2S).action);

  // With no Wi-Fi a longer hold also stops the alarm, with no double beep at 5 s
  TEST_ASSERT_EQUAL_UINT8(ACTION_STOP_ALARM, rulesFor(ringing, BUTTON_HOLD_5S).action);
  TEST_ASSERT_EQUAL_UINT8(ACTION_STOP_ALARM, rulesFor(snoozed, BUTTON_HOLD_10S).action);
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, rulesFor(ringing, BUTTON_HELD_5S).holdSound);

  EventState wifi;
  wifi.hasWifi = true;
  TEST_ASSERT_EQUAL_UINT8(SOUND_DOUBLE_BEEP, rulesFor(wifi, BUTTON_HELD_5S).holdSound);
  TEST_ASSERT_EQUAL_UINT8(ACTION_SHOW_ADDRESS, rulesFor(wifi, BUTTON_HOLD_5S).action);
  TEST_ASSERT_EQUAL_UINT8(ACTION_OPEN_HOTSPOT, rulesFor(wifi, BUTTON_HOLD_10S).action);
  TEST_ASSERT_EQUAL_UINT8(ACTION_NONE, rulesFor(wifi, BUTTON_DOWN).action);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rules_who_wins);
  RUN_TEST(test_rules_chime_waits_for_other_sounds);
  RUN_TEST(test_rules_short_press_acts_on_the_first_match);
  RUN_TEST(test_rules_holds);
  return UNITY_END();
}
