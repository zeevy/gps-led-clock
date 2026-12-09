/**
 * @file Events.h
 * @brief Alarms and the hourly chime, with no hardware (tested on the PC)
 *
 * All times here are local time in seconds from 2000-01-01, as the clock
 * shows it. Snooze and auto stop count millis(), so a time change does not
 * move them.
 *
 * @license MIT
 */

#ifndef EVENTS_H
#define EVENTS_H

#include <stdint.h>

// Days for AlarmSetting::days. Bit 0 is Sunday, like DateTimeParts::weekday.
// Join days with |, for example MONDAY | THURSDAY.
const uint8_t SUNDAY = 0x01;
const uint8_t MONDAY = 0x02;
const uint8_t TUESDAY = 0x04;
const uint8_t WEDNESDAY = 0x08;
const uint8_t THURSDAY = 0x10;
const uint8_t FRIDAY = 0x20;
const uint8_t SATURDAY = 0x40;
const uint8_t MONDAY_TO_FRIDAY = 0x3E;
const uint8_t WEEKEND = 0x41;
const uint8_t EVERY_DAY = 0x7F;
// Wi-Fi boards: an alarm switched off in the web UI keeps its days with this bit set.
// TimedEvents gets a copy with no days for it (settingsActiveAlarms() in lib/WifiLogic).
const uint8_t ALARM_OFF = 0x80;

/** @brief One alarm: the local time and the days it rings */
struct AlarmSetting {
  uint8_t hour;    // 0 to 23
  uint8_t minute;  // 0 to 59
  uint8_t days;    // SUNDAY ... SATURDAY joined with |, or EVERY_DAY
};

/** @brief true for a time of 00:00 to 23:59 and at least one day. ALARM_OFF may be set. */
bool validAlarm(const AlarmSetting& alarm);

/** @brief AlarmState::doneDay before an alarm was ever done (a blank EEPROM reads this) */
const uint16_t NO_DAY = 0xFFFF;

enum AlarmMode : uint8_t { ALARM_IDLE, ALARM_RINGING, ALARM_SNOOZED };

/** @brief What one alarm is doing now */
struct AlarmState {
  uint16_t doneDay = NO_DAY;  // local days from 2000-01-01 of the last stopped ring. Saved, so a restart does not ring it again
  uint16_t ringDay = 0;       // the day of the ring going on now
  uint8_t mode = ALARM_IDLE;
  uint32_t sinceMs = 0;       // millis() when it started to ring or was snoozed
};

/** @brief How long alarm things take */
struct EventTimes {
  uint32_t snoozeMs;       // a snoozed alarm rings again after this
  uint32_t autoStopMs;     // a ringing alarm stops by itself after this, done for the day
  uint32_t missedSeconds;  // after a start, an alarm this late or less still rings
};

// Bits of the TimedEvents::update() result
const uint8_t EVENT_ALARM_STARTED = 0x01;  // an alarm started to ring (also after a snooze)
const uint8_t EVENT_ALARM_DONE = 0x02;     // an alarm stopped by itself: save the done days
const uint8_t EVENT_CHIME = 0x04;          // a new hour started, outside the night hours

/**
 * @class TimedEvents
 * @brief Decides when alarms ring and when the hourly chime sounds.
 *
 * While the time runs on, an alarm rings when the time passes its time, so
 * it also rings when a scroll covers the minute or daylight saving jumps over
 * it. After a start, or when the time comes back after it was lost, an alarm
 * rings only if it is up to EventTimes::missedSeconds late. An alarm is done
 * for its day when it is stopped or stops by itself.
 */
class TimedEvents {
 public:
  /**
   * @param alarms the alarm settings, count of them
   * @param states one state per alarm. Fill doneDay from storage before the first update()
   * @param chime true to sound the hourly chime
   * @param nightStart, nightEnd no chime from nightStart until just before nightEnd
   * constexpr: a global made with constant values needs no start up code.
   */
  constexpr TimedEvents(const AlarmSetting* alarms, AlarmState* states, uint8_t count,
                        const EventTimes& times, bool chime, uint8_t nightStart, uint8_t nightEnd)
      : alarms_(alarms), states_(states), count_(count), times_(times), chime_(chime),
        nightStart_(nightStart), nightEnd_(nightEnd) {}

  /**
   * @brief Call often, for example every 50 ms
   * @param timeKnown false while the clock has no time; snooze and auto stop still run
   * @param localSeconds local time in seconds from 2000-01-01
   * @param nowMs millis()
   * @return EVENT_ALARM_STARTED, EVENT_ALARM_DONE and EVENT_CHIME bits
   */
  uint8_t update(bool timeKnown, uint32_t localSeconds, uint32_t nowMs);

  /**
   * @brief Call when the time was set to a new value by hand. The next
   * update() treats it like a start, so the alarms passed by the jump do not ring.
   */
  void timeJumped() { previousKnown_ = false; }

  /** @brief true while an alarm rings */
  bool ringing() const { return hasMode(ALARM_RINGING); }

  /** @brief true while an alarm is snoozed */
  bool snoozed() const { return hasMode(ALARM_SNOOZED); }

  /** @brief Snoozes every ringing alarm */
  void snooze(uint32_t nowMs);

  /**
   * @brief Stops every ringing or snoozed alarm for its day
   * @return true when a done day changed: save the done days
   */
  bool stop();

  /** @brief Milliseconds until the next snoozed alarm rings again, 0 if none */
  uint32_t snoozeLeftMs(uint32_t nowMs) const;

  /**
   * @brief A new number of alarms, from the web UI. The table and the states stay where
   * they are; the caller has put the new alarms and their states in them.
   */
  void setCount(uint8_t count) { count_ = count; }

  /** @brief New chime settings, from the web UI */
  void setChime(bool chime, uint8_t nightStart, uint8_t nightEnd) {
    chime_ = chime;
    nightStart_ = nightStart;
    nightEnd_ = nightEnd;
  }

 private:
  bool hasMode(uint8_t mode) const;
  bool isDue(uint8_t index, uint16_t day, uint32_t localSeconds) const;

  const AlarmSetting* alarms_;
  AlarmState* states_;
  uint8_t count_;
  EventTimes times_;
  bool chime_;
  uint8_t nightStart_;
  uint8_t nightEnd_;
  uint32_t previousLocal_ = 0;  // the local time at the last update()
  bool previousKnown_ = false;  // false after a start, a lost time or timeJumped()
};

/**
 * @brief For a new alarm list from the web UI: each new alarm takes the state of the same
 * alarm in the old list (same time and days, on or off), so a stopped, ringing or snoozed
 * alarm stays that way. A new or changed alarm starts fresh. Each old state is given once.
 * @param newStates must not be oldStates
 */
void carryAlarmStates(const AlarmSetting* oldAlarms, const AlarmState* oldStates, uint8_t oldCount,
                      const AlarmSetting* newAlarms, AlarmState* newStates, uint8_t newCount);

/**
 * @brief The loop of carryAlarmStates() and carryClearedDays(): each new item takes the
 * value of the first old item that same() matches and that has not given its value yet.
 * Any other new item gets fresh. At most 16 old items.
 */
template <typename Item, typename Value, typename Same>
void carryValues(const Item* oldList, const Value* oldValues, uint8_t oldCount, const Item* newList,
                 Value* newValues, uint8_t newCount, const Value& fresh, Same same) {
  uint16_t given = 0;  // bit j: old value j went to a new item already
  for (uint8_t i = 0; i < newCount; i++) {
    newValues[i] = fresh;
    for (uint8_t j = 0; j < oldCount; j++) {
      if (!(given & (1u << j)) && same(newList[i], oldList[j])) {
        newValues[i] = oldValues[j];
        given |= 1u << j;
        break;
      }
    }
  }
}

/** @brief The next ring of any alarm, for the web UI */
struct NextAlarm {
  uint8_t hour;
  uint8_t minute;
  uint8_t daysAhead;  // 0 today, 1 tomorrow, up to 7: the same day next week
};

/**
 * @brief Finds the next alarm after the local time. An alarm stopped for today counts
 * from tomorrow.
 * @return false when no alarm has a day
 */
bool nextAlarm(const AlarmSetting* alarms, const AlarmState* states, uint8_t count, uint32_t localSeconds,
               NextAlarm* next);

#endif // EVENTS_H
