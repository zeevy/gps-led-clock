/**
 * @file Events.cpp
 * @brief Alarms and the hourly chime (see Events.h)
 *
 * @license MIT
 */

#include "Events.h"

#include "ClockLogic.h"

static const uint32_t SECONDS_PER_DAY = 86400UL;
static const uint32_t SECONDS_PER_HOUR = 3600UL;

TimedEvents::TimedEvents(const AlarmSetting* alarms, AlarmState* states, uint8_t count,
                         const EventTimes& times, bool chime, uint8_t nightStart, uint8_t nightEnd)
    : alarms_(alarms), states_(states), count_(count), times_(times), chime_(chime),
      nightStart_(nightStart), nightEnd_(nightEnd) {}

bool TimedEvents::hasMode(uint8_t mode) const {
  for (uint8_t i = 0; i < count_; i++) {
    if (states_[i].mode == mode) return true;
  }
  return false;
}

bool validAlarm(const AlarmSetting& alarm) {
  return alarm.hour < 24 && alarm.minute < 60 && (alarm.days & EVERY_DAY) != 0;
}

void carryAlarmStates(const AlarmSetting* oldAlarms, const AlarmState* oldStates, uint8_t oldCount,
                      const AlarmSetting* newAlarms, AlarmState* newStates, uint8_t newCount) {
  uint16_t given = 0;  // bit j: old state j went to a new alarm already
  for (uint8_t i = 0; i < newCount; i++) {
    newStates[i] = AlarmState();
    for (uint8_t j = 0; j < oldCount; j++) {
      const AlarmSetting& a = newAlarms[i];
      const AlarmSetting& b = oldAlarms[j];
      if (!(given & (1u << j)) && a.hour == b.hour && a.minute == b.minute && a.days == b.days) {
        newStates[i] = oldStates[j];
        given |= 1u << j;
        break;
      }
    }
  }
}

bool TimedEvents::isDue(uint8_t index, uint16_t day, uint32_t localSeconds) const {
  const AlarmSetting& alarm = alarms_[index];
  if (!(alarm.days & (1 << weekdayOf(day)))) return false;
  if (states_[index].doneDay == day) return false;

  uint32_t at = day * SECONDS_PER_DAY + alarm.hour * SECONDS_PER_HOUR + alarm.minute * 60UL;
  if (previousKnown_) {
    return previousLocal_ < at && at <= localSeconds;  // the time passed it since the last update
  }
  return at <= localSeconds && localSeconds - at < times_.missedSeconds;
}

uint8_t TimedEvents::update(bool timeKnown, uint32_t localSeconds, uint32_t nowMs) {
  uint8_t result = 0;

  for (uint8_t i = 0; i < count_; i++) {
    AlarmState& state = states_[i];
    if (state.mode == ALARM_SNOOZED && nowMs - state.sinceMs >= times_.snoozeMs) {
      state.mode = ALARM_RINGING;
      state.sinceMs = nowMs;
      result |= EVENT_ALARM_STARTED;
    } else if (state.mode == ALARM_RINGING && nowMs - state.sinceMs >= times_.autoStopMs) {
      state.mode = ALARM_IDLE;
      state.doneDay = state.ringDay;
      result |= EVENT_ALARM_DONE;
    }
  }

  if (!timeKnown) {
    previousKnown_ = false;
    return result;
  }

  // Check today and yesterday, so an alarm just before midnight still rings
  // after a start just after midnight.
  uint16_t today = localSeconds / SECONDS_PER_DAY;
  uint16_t firstDay = today > 0 ? today - 1 : 0;
  for (uint8_t i = 0; i < count_; i++) {
    AlarmState& state = states_[i];
    if (state.mode != ALARM_IDLE) continue;
    for (uint16_t day = firstDay; day <= today; day++) {
      if (isDue(i, day, localSeconds)) {
        state.mode = ALARM_RINGING;
        state.sinceMs = nowMs;
        state.ringDay = day;
        result |= EVENT_ALARM_STARTED;
        break;
      }
    }
  }

  if (chime_ && previousKnown_) {
    uint32_t hourStart = localSeconds - localSeconds % SECONDS_PER_HOUR;
    uint8_t hour = (hourStart / SECONDS_PER_HOUR) % 24;
    if (previousLocal_ < hourStart && hourStart <= localSeconds &&
        !isNightHour(hour, nightStart_, nightEnd_)) {
      result |= EVENT_CHIME;
    }
  }

  previousLocal_ = localSeconds;
  previousKnown_ = true;
  return result;
}

void TimedEvents::snooze(uint32_t nowMs) {
  for (uint8_t i = 0; i < count_; i++) {
    if (states_[i].mode == ALARM_RINGING) {
      states_[i].mode = ALARM_SNOOZED;
      states_[i].sinceMs = nowMs;
    }
  }
}

bool TimedEvents::stop() {
  bool changed = false;
  for (uint8_t i = 0; i < count_; i++) {
    AlarmState& state = states_[i];
    if (state.mode != ALARM_IDLE) {
      state.mode = ALARM_IDLE;
      if (state.doneDay != state.ringDay) {
        state.doneDay = state.ringDay;
        changed = true;
      }
    }
  }
  return changed;
}

uint32_t TimedEvents::snoozeLeftMs(uint32_t nowMs) const {
  uint32_t shortest = 0;
  bool found = false;
  for (uint8_t i = 0; i < count_; i++) {
    if (states_[i].mode != ALARM_SNOOZED) continue;
    uint32_t elapsed = nowMs - states_[i].sinceMs;
    uint32_t left = elapsed >= times_.snoozeMs ? 0 : times_.snoozeMs - elapsed;
    if (!found || left < shortest) {
      shortest = left;
      found = true;
    }
  }
  return shortest;
}

bool nextAlarm(const AlarmSetting* alarms, const AlarmState* states, uint8_t count, uint32_t localSeconds,
               NextAlarm* next) {
  uint16_t today = localSeconds / SECONDS_PER_DAY;
  uint32_t secondOfDay = localSeconds % SECONDS_PER_DAY;
  uint32_t best = 0xFFFFFFFF;
  for (uint8_t i = 0; i < count; i++) {
    uint32_t at = alarms[i].hour * SECONDS_PER_HOUR + alarms[i].minute * 60UL;
    for (uint8_t days = 0; days <= 7; days++) {
      if (!(alarms[i].days & (1 << weekdayOf(today + days)))) continue;
      if (days == 0 && (at <= secondOfDay || states[i].doneDay == today)) continue;
      uint32_t wait = days * SECONDS_PER_DAY + at - secondOfDay;
      if (wait < best) {
        best = wait;
        next->hour = alarms[i].hour;
        next->minute = alarms[i].minute;
        next->daysAhead = days;
      }
      break;  // the first day this alarm rings
    }
  }
  return best != 0xFFFFFFFF;
}
