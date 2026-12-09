// Unit tests for the alarms and the chime in lib/ClockLogic/Events, and one whole
// day with the rule table. They run on the PC: pio test -e native
// 2026-12-05 is a Saturday, 2026-12-06 a Sunday and 2026-12-07 a Monday.

#include <unity.h>

#include "Button.h"
#include "ClockLogic.h"
#include "Events.h"
#include "Rules.h"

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

static void test_next_alarm() {
  // Sunday 2026-12-06 at 07:00
  uint32_t sunday7 = secondsSince2000(2026, 12, 6, 7, 0, 0);
  uint16_t today = sunday7 / 86400;
  const AlarmSetting alarms[] = { { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND }, { 5, 0, 0 } };
  AlarmState states[3];
  NextAlarm next;

  TEST_ASSERT_TRUE(nextAlarm(alarms, states, 3, sunday7, &next));
  TEST_ASSERT_EQUAL_UINT8(8, next.hour);  // today at 08:00
  TEST_ASSERT_EQUAL_UINT8(0, next.minute);
  TEST_ASSERT_EQUAL_UINT8(0, next.daysAhead);

  states[1].doneDay = today;  // stopped for today: Monday 06:30 comes first
  TEST_ASSERT_TRUE(nextAlarm(alarms, states, 3, sunday7, &next));
  TEST_ASSERT_EQUAL_UINT8(6, next.hour);
  TEST_ASSERT_EQUAL_UINT8(30, next.minute);
  TEST_ASSERT_EQUAL_UINT8(1, next.daysAhead);

  // Only a Sunday alarm, at 07:00 exactly: it is ringing now, so the next is in a week
  const AlarmSetting weekly[] = { { 7, 0, SUNDAY } };
  AlarmState one[1];
  TEST_ASSERT_TRUE(nextAlarm(weekly, one, 1, sunday7, &next));
  TEST_ASSERT_EQUAL_UINT8(7, next.daysAhead);

  // An alarm with no days never rings
  TEST_ASSERT_FALSE(nextAlarm(alarms + 2, states + 2, 1, sunday7, &next));
  TEST_ASSERT_FALSE(nextAlarm(alarms, states, 0, sunday7, &next));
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
  RUN_TEST(test_next_alarm);
  RUN_TEST(test_valid_alarm);
  RUN_TEST(test_new_alarm_list_keeps_a_ringing_alarm_ringing);
  RUN_TEST(test_new_alarm_list_gives_each_old_state_once);
  RUN_TEST(test_chime_on_the_hour);
  RUN_TEST(test_no_chime_at_night_after_a_start_or_when_off);
  RUN_TEST(test_one_whole_day);
  RUN_TEST(test_events_made_at_build_time);
  return UNITY_END();
}
