// Unit tests for the alarms, the chime, the button, the sounds and the rule table
// in lib/ClockLogic. They run on the PC: pio test -e native
// 2026-12-05 is a Saturday, 2026-12-06 a Sunday and 2026-12-07 a Monday.

#include <unity.h>

#include "Button.h"
#include "ClockLogic.h"
#include "Events.h"
#include "Message.h"
#include "Rules.h"
#include "Sound.h"

void setUp() {}
void tearDown() {}

static const uint32_t MINUTE_MS = 60000UL;
static const EventTimes TIMES = { 9 * MINUTE_MS, 2 * MINUTE_MS, 15 * 60UL };

// Local time in seconds from 2000-01-01
static uint32_t at(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second) {
  return secondsSince2000(year, month, day, hour, minute, second);
}

static uint16_t dayOf(uint32_t localSeconds) {
  return localSeconds / 86400UL;
}

// ---------------------------------------------------------------------------
// Alarms
// ---------------------------------------------------------------------------

static void test_alarm_rings_when_the_time_passes_it() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);

  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 7, 6, 29, 59), 0));
  TEST_ASSERT_FALSE(events.ringing());
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 12, 7, 6, 30, 0), 1000));
  TEST_ASSERT_TRUE(events.ringing());
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 7, 6, 30, 1), 2000));
}

static void test_alarm_rings_when_a_scroll_covers_the_minute() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);

  events.update(true, at(2026, 12, 7, 6, 29, 50), 0);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 12, 7, 6, 31, 10), 80000));
}

static void test_alarm_rings_only_on_its_days() {
  AlarmSetting alarms[] = { { 6, 30, MONDAY_TO_FRIDAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);

  events.update(true, at(2026, 12, 5, 6, 29, 0), 0);   // Saturday
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 5, 6, 31, 0), 120000));
  events.update(true, at(2026, 12, 7, 6, 29, 0), 0);   // Monday
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 12, 7, 6, 30, 0), 60000));
}

static void test_weekday_bits() {
  // Bit n is weekday n of DateTimeParts (0 = Sunday)
  TEST_ASSERT_EQUAL_UINT8(1 << dateTimeFromSeconds(at(2026, 12, 6, 0, 0, 0)).weekday, SUNDAY);
  TEST_ASSERT_EQUAL_UINT8(1 << dateTimeFromSeconds(at(2026, 12, 7, 0, 0, 0)).weekday, MONDAY);
  TEST_ASSERT_EQUAL_UINT8(1 << dateTimeFromSeconds(at(2026, 12, 5, 0, 0, 0)).weekday, SATURDAY);
  TEST_ASSERT_EQUAL_UINT8(MONDAY | TUESDAY | WEDNESDAY | THURSDAY | FRIDAY, MONDAY_TO_FRIDAY);
  TEST_ASSERT_EQUAL_UINT8(SATURDAY | SUNDAY, WEEKEND);
  TEST_ASSERT_EQUAL_UINT8(MONDAY_TO_FRIDAY | WEEKEND, EVERY_DAY);
}

static void test_snooze_rings_again_after_9_minutes() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);
  uint32_t t = at(2026, 12, 7, 6, 29, 59);

  events.update(true, t, 0);
  events.update(true, t + 1, 1000);
  events.snooze(5000);
  TEST_ASSERT_FALSE(events.ringing());
  TEST_ASSERT_TRUE(events.snoozed());
  TEST_ASSERT_EQUAL_UINT32(9 * MINUTE_MS, events.snoozeLeftMs(5000));
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, t + 545, 5000 + 9 * MINUTE_MS - 1));
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, t + 546, 5000 + 9 * MINUTE_MS));
  TEST_ASSERT_TRUE(events.ringing());
  TEST_ASSERT_EQUAL_UINT32(0, events.snoozeLeftMs(5000 + 9 * MINUTE_MS));
}

static void test_alarm_stops_by_itself_after_2_minutes() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);
  uint32_t t = at(2026, 12, 7, 6, 30, 0);

  events.update(true, t - 1, 0);
  events.update(true, t, 1000);
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, t + 119, 1000 + 2 * MINUTE_MS - 1));
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_DONE, events.update(true, t + 120, 1000 + 2 * MINUTE_MS));
  TEST_ASSERT_FALSE(events.ringing());
  TEST_ASSERT_EQUAL_UINT16(dayOf(t), states[0].doneDay);

  // Done for the day, rings again the next day
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, t + 600, 700000));
  events.update(true, t + 86399, 800000);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, t + 86400, 801000));
}

static void test_stop_marks_ringing_and_snoozed_alarms_done() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY }, { 6, 30, EVERY_DAY } };
  AlarmState states[2];
  TimedEvents events(alarms, states, 2, TIMES, false, 21, 7);
  uint32_t t = at(2026, 12, 7, 6, 30, 0);

  events.update(true, t - 1, 0);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, t, 1000));   // both ring
  TEST_ASSERT_EQUAL_UINT8(ALARM_RINGING, states[0].mode);
  TEST_ASSERT_EQUAL_UINT8(ALARM_RINGING, states[1].mode);
  events.snooze(2000);   // a short press snoozes both
  TEST_ASSERT_EQUAL_UINT8(ALARM_SNOOZED, states[0].mode);
  TEST_ASSERT_EQUAL_UINT8(ALARM_SNOOZED, states[1].mode);
  TEST_ASSERT_TRUE(events.stop());
  TEST_ASSERT_FALSE(events.snoozed());
  TEST_ASSERT_EQUAL_UINT16(dayOf(t), states[0].doneDay);
  TEST_ASSERT_EQUAL_UINT16(dayOf(t), states[1].doneDay);
  TEST_ASSERT_FALSE(events.stop());   // nothing left to stop
}

static void test_missed_alarm_rings_up_to_15_minutes_late_after_a_start() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  uint32_t t = at(2026, 12, 7, 6, 30, 0);

  AlarmState late[1];
  TimedEvents first(alarms, late, 1, TIMES, false, 21, 7);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, first.update(true, t + 15 * 60 - 1, 0));

  AlarmState tooLate[1];
  TimedEvents second(alarms, tooLate, 1, TIMES, false, 21, 7);
  TEST_ASSERT_EQUAL_UINT8(0, second.update(true, t + 15 * 60, 0));
  TEST_ASSERT_EQUAL_UINT8(0, second.update(true, t + 15 * 60 + 1, 1000));
}

static void test_restart_after_the_alarm_was_stopped() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  uint32_t t = at(2026, 12, 7, 6, 30, 0);
  AlarmState states[1];
  states[0].doneDay = dayOf(t);   // read from EEPROM: stopped today
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, t + 60, 0));
}

static void test_restart_while_the_alarm_rings() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  uint32_t t = at(2026, 12, 7, 6, 30, 0);
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);
  events.update(true, t - 1, 0);
  events.update(true, t, 1000);
  TEST_ASSERT_TRUE(events.ringing());

  // Power cut: only the done day is saved, and it was not done
  AlarmState afterRestart[1];
  afterRestart[0].doneDay = states[0].doneDay;
  TimedEvents restarted(alarms, afterRestart, 1, TIMES, false, 21, 7);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, restarted.update(true, t + 40, 0));
}

static void test_alarm_before_midnight_rings_after_a_start_after_midnight() {
  AlarmSetting alarms[] = { { 23, 55, MONDAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);
  uint32_t t = at(2026, 12, 8, 0, 5, 0);   // Tuesday 00:05, 10 minutes after Monday 23:55
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, t, 0));
  TEST_ASSERT_EQUAL_UINT16(dayOf(at(2026, 12, 7, 0, 0, 0)), states[0].ringDay);
  events.stop();
  TEST_ASSERT_EQUAL_UINT16(dayOf(at(2026, 12, 7, 0, 0, 0)), states[0].doneDay);
}

static void test_lost_time_uses_the_missed_window() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);

  events.update(true, at(2026, 12, 7, 6, 20, 0), 0);
  events.update(false, 0, 1000);   // no time from 06:20 ...
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 7, 6, 50, 0), 2000));   // ... until 06:50: 20 min late

  events.update(true, at(2026, 12, 8, 6, 20, 0), 3000);
  events.update(false, 0, 4000);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 12, 8, 6, 40, 0), 5000));   // 10 min late
}

static void test_set_time_does_not_ring_the_alarms_it_jumps_over() {
  AlarmSetting alarms[] = { { 6, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);

  events.update(true, at(2026, 12, 7, 5, 0, 0), 0);
  events.timeJumped();   // set to 09:00 by hand
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 7, 9, 0, 0), 1000));
  events.timeJumped();   // set to 06:29:50 by hand
  events.update(true, at(2026, 12, 7, 6, 29, 50), 2000);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 12, 7, 6, 30, 0), 12000));
}

static void test_daylight_saving_jump_forward_still_rings() {
  // The clock jumps from 01:59:59 to 03:00:00. An alarm at 02:30 rings at 03:00.
  AlarmSetting alarms[] = { { 2, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);

  events.update(true, at(2026, 3, 29, 1, 59, 59), 0);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 3, 29, 3, 0, 0), 1000));
}

static void test_daylight_saving_jump_back_rings_once() {
  // The clock goes back from 01:59:59 to 01:00:00, so 01:30 comes twice
  AlarmSetting alarms[] = { { 1, 30, EVERY_DAY } };
  AlarmState states[1];
  TimedEvents events(alarms, states, 1, TIMES, false, 21, 7);

  events.update(true, at(2026, 10, 25, 1, 29, 59), 0);
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 10, 25, 1, 30, 0), 1000));
  events.stop();
  events.update(true, at(2026, 10, 25, 1, 59, 59), 2000);
  events.update(true, at(2026, 10, 25, 1, 0, 0), 3000);
  events.update(true, at(2026, 10, 25, 1, 29, 59), 4000);
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 10, 25, 1, 30, 0), 5000));
}

// ---------------------------------------------------------------------------
// Alarm lists from the web UI
// ---------------------------------------------------------------------------

static void test_valid_alarm() {
  TEST_ASSERT_TRUE(validAlarm({ 6, 30, EVERY_DAY }));
  TEST_ASSERT_TRUE(validAlarm({ 23, 59, MONDAY | ALARM_OFF }));
  TEST_ASSERT_FALSE(validAlarm({ 24, 0, EVERY_DAY }));
  TEST_ASSERT_FALSE(validAlarm({ 6, 60, EVERY_DAY }));
  TEST_ASSERT_FALSE(validAlarm({ 6, 30, 0 }));
  TEST_ASSERT_FALSE(validAlarm({ 6, 30, ALARM_OFF }));
}

static void test_new_alarm_list_keeps_a_ringing_alarm_ringing() {
  AlarmSetting alarms[8] = { { 6, 30, EVERY_DAY }, { 7, 0, EVERY_DAY } };
  AlarmState states[8];
  TimedEvents events(alarms, states, 2, TIMES, false, 21, 7);
  events.update(true, at(2026, 12, 7, 6, 29, 59), 0);
  events.update(true, at(2026, 12, 7, 6, 30, 0), 1000);
  TEST_ASSERT_TRUE(events.ringing());

  // A new alarm comes first, 06:30 stays, 07:00 moves to 07:15
  AlarmSetting next[] = { { 5, 0, EVERY_DAY }, { 6, 30, EVERY_DAY }, { 7, 15, EVERY_DAY } };
  AlarmState carried[3];
  carryAlarmStates(alarms, states, 2, next, carried, 3);
  TEST_ASSERT_EQUAL_UINT8(ALARM_IDLE, carried[0].mode);
  TEST_ASSERT_EQUAL_UINT8(ALARM_RINGING, carried[1].mode);
  TEST_ASSERT_EQUAL_UINT8(ALARM_IDLE, carried[2].mode);

  // As src/Alerts.cpp does it: the new list and states in place, then the new count
  for (uint8_t i = 0; i < 3; i++) {
    alarms[i] = next[i];
    states[i] = carried[i];
  }
  events.setCount(3);
  TEST_ASSERT_TRUE(events.ringing());
  TEST_ASSERT_TRUE(events.stop());
  TEST_ASSERT_EQUAL_UINT16(dayOf(at(2026, 12, 7, 0, 0, 0)), states[1].doneDay);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, states[2].doneDay);

  // 05:00 has passed and does not ring; 07:15 rings today
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 7, 7, 14, 59), 2000));
  TEST_ASSERT_EQUAL_UINT8(EVENT_ALARM_STARTED, events.update(true, at(2026, 12, 7, 7, 15, 0), 3000));
}

static void test_new_alarm_list_gives_each_old_state_once() {
  AlarmSetting before[] = { { 6, 30, EVERY_DAY }, { 6, 30, EVERY_DAY } };
  AlarmState beforeStates[2];
  beforeStates[0].doneDay = 9837;
  beforeStates[1].doneDay = 9838;
  AlarmSetting after[] = {
    { 6, 30, EVERY_DAY | ALARM_OFF },  // switched off is a change
    { 6, 30, EVERY_DAY },
    { 6, 30, EVERY_DAY },
    { 6, 30, EVERY_DAY },
  };
  AlarmState afterStates[4];
  carryAlarmStates(before, beforeStates, 2, after, afterStates, 4);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, afterStates[0].doneDay);
  TEST_ASSERT_EQUAL_UINT16(9837, afterStates[1].doneDay);
  TEST_ASSERT_EQUAL_UINT16(9838, afterStates[2].doneDay);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, afterStates[3].doneDay);

  carryAlarmStates(before, beforeStates, 2, after, afterStates, 0);  // an empty list is fine
}

// ---------------------------------------------------------------------------
// Message
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Chime
// ---------------------------------------------------------------------------

static void test_chime_on_the_hour() {
  TimedEvents events(nullptr, nullptr, 0, TIMES, true, 21, 7);
  events.update(true, at(2026, 12, 7, 7, 59, 59), 0);
  TEST_ASSERT_EQUAL_UINT8(EVENT_CHIME, events.update(true, at(2026, 12, 7, 8, 0, 0), 1000));
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 7, 8, 0, 1), 2000));
  // A scroll covered the start of the hour
  events.update(true, at(2026, 12, 7, 8, 59, 50), 3000);
  TEST_ASSERT_EQUAL_UINT8(EVENT_CHIME, events.update(true, at(2026, 12, 7, 9, 0, 20), 4000));
}

static void test_no_chime_at_night_after_a_start_or_when_off() {
  TimedEvents events(nullptr, nullptr, 0, TIMES, true, 21, 7);
  events.update(true, at(2026, 12, 7, 20, 59, 59), 0);
  TEST_ASSERT_EQUAL_UINT8(0, events.update(true, at(2026, 12, 7, 21, 0, 0), 1000));   // night from 21:00
  events.update(true, at(2026, 12, 8, 6, 59, 59), 2000);
  TEST_ASSERT_EQUAL_UINT8(EVENT_CHIME, events.update(true, at(2026, 12, 8, 7, 0, 0), 3000));   // day from 07:00

  TimedEvents started(nullptr, nullptr, 0, TIMES, true, 21, 7);
  TEST_ASSERT_EQUAL_UINT8(0, started.update(true, at(2026, 12, 7, 8, 0, 0), 0));   // first update after a start

  TimedEvents off(nullptr, nullptr, 0, TIMES, false, 21, 7);
  off.update(true, at(2026, 12, 7, 7, 59, 59), 0);
  TEST_ASSERT_EQUAL_UINT8(0, off.update(true, at(2026, 12, 7, 8, 0, 0), 1000));
}

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Sounds
// ---------------------------------------------------------------------------

// Runs the player in 1 ms steps from fromMs to toMs and checks the tone at the end
static void runSound(SoundPlayer& player, uint32_t fromMs, uint32_t toMs) {
  for (uint32_t ms = fromMs; ms <= toMs; ms++) player.update(ms);
}

static void test_sound_beep_plays_once() {
  SoundPlayer player;
  TEST_ASSERT_FALSE(player.update(0));
  player.play(SOUND_BEEP, 0);
  TEST_ASSERT_TRUE(player.update(0));
  TEST_ASSERT_EQUAL_UINT16(3000, player.frequency());
  TEST_ASSERT_FALSE(player.update(59));
  TEST_ASSERT_TRUE(player.update(60));
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, player.sound());
}

static void test_sound_chime_and_double_beep() {
  SoundPlayer player;
  player.play(SOUND_CHIME, 0);
  runSound(player, 0, 299);
  TEST_ASSERT_EQUAL_UINT16(1568, player.frequency());
  runSound(player, 300, 799);
  TEST_ASSERT_EQUAL_UINT16(1319, player.frequency());
  runSound(player, 800, 800);
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());

  player.play(SOUND_DOUBLE_BEEP, 1000);
  runSound(player, 1000, 1059);
  TEST_ASSERT_EQUAL_UINT16(3000, player.frequency());
  runSound(player, 1060, 1139);
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  runSound(player, 1140, 1199);
  TEST_ASSERT_EQUAL_UINT16(3000, player.frequency());
  runSound(player, 1200, 1200);
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, player.sound());
}

static void test_sound_alarm_repeats_until_stopped() {
  SoundPlayer player;
  player.play(SOUND_ALARM, 0);
  runSound(player, 0, 1299);   // 4 beeps and the pause take 1300 ms
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  runSound(player, 1300, 1300);
  TEST_ASSERT_EQUAL_UINT16(2700, player.frequency());   // again from the start
  TEST_ASSERT_EQUAL_UINT8(SOUND_ALARM, player.sound());
  player.stop();
  TEST_ASSERT_TRUE(player.update(1301));
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, player.sound());
}

// ---------------------------------------------------------------------------
// Rule table
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// One whole day with a fake clock
// ---------------------------------------------------------------------------

// Monday 2026-12-07 in steps of 1 s, with the GPS setting the own clock every
// second, as on the clock. Alarms at 06:30 (Monday to Friday), 07:00 and 12:00
// (every day), the chime on, night from 21:00 to 07:00. On the way:
// - 06:30:20 a short press snoozes the first alarm. It rings again at 06:39:20
//   and stops by itself 2 minutes later.
// - 07:00:30 a 2 s hold stops the second alarm. The 07:00 chime waits for it.
// - 10:00:00 to 10:01:00 the GPS sends nothing. The own clock carries on.
// - 12:00:10 the power is cut. The clock starts again at 12:00:12 with only the
//   saved done days, and the 12:00 alarm rings again. 12:01:00 stops it.
static void test_one_whole_day() {
  const int32_t utcOffset = 19800;   // India, +5:30
  AlarmSetting alarms[] = { { 6, 30, MONDAY_TO_FRIDAY }, { 7, 0, EVERY_DAY }, { 12, 0, EVERY_DAY } };
  AlarmState states[3];
  AlarmState saved[3];   // what EEPROM holds
  TimedEvents* events = new TimedEvents(alarms, states, 3, TIMES, true, 21, 7);
  OwnClock clock;

  uint32_t dayStart = at(2026, 12, 7, 0, 0, 0);
  uint32_t rings[8];
  uint8_t ringCount = 0;
  uint8_t chimes = 0;
  bool powerOff = false;

  for (uint32_t second = 0; second <= 86400; second++) {
    uint32_t local = dayStart + second;
    uint32_t ms = second * 1000 + 7;   // the GPS sentence comes a little after the second
    bool gpsGap = local >= at(2026, 12, 7, 10, 0, 0) && local < at(2026, 12, 7, 10, 1, 0);

    if (local == at(2026, 12, 7, 12, 0, 10)) {
      // Power cut: RAM is lost, the done days stay
      delete events;
      for (uint8_t i = 0; i < 3; i++) {
        states[i] = AlarmState();
        states[i].doneDay = saved[i].doneDay;
      }
      events = new TimedEvents(alarms, states, 3, TIMES, true, 21, 7);
      clock = OwnClock();
      powerOff = true;
    }
    if (local == at(2026, 12, 7, 12, 0, 12)) powerOff = false;
    if (powerOff) continue;

    if (!gpsGap) clock.set(local - utcOffset, ms, 3600000UL);
    for (uint32_t step = 0; step < 1000; step += 50) {   // checked every 50 ms, as on the clock
      bool known = clock.update(ms + step);
      TEST_ASSERT_TRUE(known);
      uint8_t happened = events->update(known, clock.seconds() + utcOffset, ms + step);

      if (happened & EVENT_ALARM_STARTED) {
        TEST_ASSERT_TRUE(ringCount < 8);
        rings[ringCount++] = clock.seconds() + utcOffset;
      }
      if (happened & EVENT_ALARM_DONE) {
        for (uint8_t i = 0; i < 3; i++) saved[i].doneDay = states[i].doneDay;
      }
      EventState state;
      state.alarmRinging = events->ringing();
      state.alarmSnoozed = events->snoozed();
      state.chimeDue = happened & EVENT_CHIME;
      if (rulesFor(state, BUTTON_NONE).playChime) chimes++;
    }

    if (local == at(2026, 12, 7, 6, 30, 20)) events->snooze(ms);
    if (local == at(2026, 12, 7, 7, 0, 30) || local == at(2026, 12, 7, 12, 1, 0)) {
      TEST_ASSERT_TRUE(events->stop());
      for (uint8_t i = 0; i < 3; i++) saved[i].doneDay = states[i].doneDay;
    }
  }
  delete events;

  uint32_t expected[] = {
    at(2026, 12, 7, 6, 30, 0),
    at(2026, 12, 7, 6, 39, 20),   // after the snooze
    at(2026, 12, 7, 7, 0, 0),
    at(2026, 12, 7, 12, 0, 0),
    at(2026, 12, 7, 12, 0, 12),   // after the power cut
  };
  TEST_ASSERT_EQUAL_UINT8(5, ringCount);
  TEST_ASSERT_EQUAL_UINT32_ARRAY(expected, rings, 5);

  // 08:00 to 20:00 is 13 hours. 12:00 is skipped because that alarm rang, and
  // 07:00 for the same reason. 21:00 to 06:00 is night.
  TEST_ASSERT_EQUAL_UINT8(12, chimes);

  // The first alarm stopped by itself, the others were stopped: all done today
  TEST_ASSERT_EQUAL_UINT16(dayOf(dayStart), saved[0].doneDay);
  TEST_ASSERT_EQUAL_UINT16(dayOf(dayStart), saved[1].doneDay);
  TEST_ASSERT_EQUAL_UINT16(dayOf(dayStart), saved[2].doneDay);
}

// The constructor is constexpr, so the clock's global TimedEvents needs no start up
// code. If that is lost, this stops building.
static constexpr EventTimes CONSTANT_TIMES = { 1000, 2000, 60 };
static constexpr TimedEvents CONSTANT_EVENTS(nullptr, nullptr, 0, CONSTANT_TIMES, false, 21, 7);

static void test_events_made_at_build_time() {
  TEST_ASSERT_FALSE(CONSTANT_EVENTS.ringing());
  TEST_ASSERT_FALSE(CONSTANT_EVENTS.snoozed());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_alarm_rings_when_the_time_passes_it);
  RUN_TEST(test_alarm_rings_when_a_scroll_covers_the_minute);
  RUN_TEST(test_alarm_rings_only_on_its_days);
  RUN_TEST(test_weekday_bits);
  RUN_TEST(test_snooze_rings_again_after_9_minutes);
  RUN_TEST(test_alarm_stops_by_itself_after_2_minutes);
  RUN_TEST(test_stop_marks_ringing_and_snoozed_alarms_done);
  RUN_TEST(test_missed_alarm_rings_up_to_15_minutes_late_after_a_start);
  RUN_TEST(test_restart_after_the_alarm_was_stopped);
  RUN_TEST(test_restart_while_the_alarm_rings);
  RUN_TEST(test_alarm_before_midnight_rings_after_a_start_after_midnight);
  RUN_TEST(test_lost_time_uses_the_missed_window);
  RUN_TEST(test_set_time_does_not_ring_the_alarms_it_jumps_over);
  RUN_TEST(test_daylight_saving_jump_forward_still_rings);
  RUN_TEST(test_daylight_saving_jump_back_rings_once);
  RUN_TEST(test_valid_alarm);
  RUN_TEST(test_new_alarm_list_keeps_a_ringing_alarm_ringing);
  RUN_TEST(test_new_alarm_list_gives_each_old_state_once);
  RUN_TEST(test_message_scrolls_once_with_one_beep);
  RUN_TEST(test_message_repeats_with_the_gap_until_its_minutes_pass);
  RUN_TEST(test_message_cut_by_an_alarm_scrolls_again);
  RUN_TEST(test_message_replaced_or_stopped_during_its_scroll);
  RUN_TEST(test_message_keeps_32_characters);
  RUN_TEST(test_message_across_the_millis_wrap);
  RUN_TEST(test_chime_on_the_hour);
  RUN_TEST(test_no_chime_at_night_after_a_start_or_when_off);
  RUN_TEST(test_button_debounce);
  RUN_TEST(test_button_presses_by_length);
  RUN_TEST(test_button_held_events_come_at_2_5_and_10_s);
  RUN_TEST(test_button_across_the_millis_wrap);
  RUN_TEST(test_sound_beep_plays_once);
  RUN_TEST(test_sound_chime_and_double_beep);
  RUN_TEST(test_sound_alarm_repeats_until_stopped);
  RUN_TEST(test_rules_who_wins);
  RUN_TEST(test_rules_chime_waits_for_other_sounds);
  RUN_TEST(test_rules_short_press_acts_on_the_first_match);
  RUN_TEST(test_rules_holds);
  RUN_TEST(test_one_whole_day);
  RUN_TEST(test_events_made_at_build_time);
  return UNITY_END();
}
