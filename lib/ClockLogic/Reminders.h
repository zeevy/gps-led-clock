/**
 * @file Reminders.h
 * @brief Reminders and countdowns, with no hardware (tested on the PC)
 *
 * Times are local time in seconds from 2000-01-01 and days are local days
 * from 2000-01-01, as in Events.h.
 *
 * @license MIT
 */

#ifndef REMINDERS_H
#define REMINDERS_H

#include <stddef.h>
#include <stdint.h>

#include "Events.h"

// Reminder::repeat is a day set like the alarms (EVERY_DAY, MONDAY | THURSDAY),
// or one of these
const uint8_t ONCE = 0x80;     // on the date, in the year given
const uint8_t MONTHLY = 0x81;  // on the day every month. 29 to 31 fall on the last day of a shorter month
const uint8_t YEARLY = 0x82;   // on the date every year. 29 February falls on 28 February in other years

/** @brief At most 32 characters and the end mark */
const uint8_t REMINDER_TEXT_SIZE = 33;

/** @brief Most reminders: one bit each in Reminders::showing() */
const uint8_t MAX_REMINDERS = 8;

/** @brief The longest countdown: Reminder::countdownDays is one byte */
const uint8_t COUNTDOWN_MAX_DAYS = 255;

/** @brief Room for the longest text of formatReminder(): "255 DAYS TO " and 32 characters */
const uint8_t REMINDER_MESSAGE_SIZE = REMINDER_TEXT_SIZE + 12;

/**
 * @brief One reminder, in the order of config.h:
 * { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" }
 */
struct Reminder {
  uint8_t repeat;         // ONCE, MONTHLY, YEARLY or a day set
  uint16_t year;          // ONCE only
  uint8_t day;            // ONCE, MONTHLY and YEARLY: 1 to 31
  uint8_t month;          // ONCE and YEARLY: 1 to 12
  uint8_t hour;           // 0 to 23, local time
  uint8_t minute;
  uint8_t countdownDays;  // "12 DAYS TO CHRISTMAS" for this many days before, 0 for none
  char text[REMINDER_TEXT_SIZE];
};

/**
 * @brief The first day from `from` on that the reminder falls on, or NO_DAY
 * when there is none (a ONCE date that has passed, or a bad date)
 */
uint16_t nextReminderDay(const Reminder& reminder, uint16_t from);

/**
 * @brief true for a reminder that can fall on a day: a real date for ONCE (2024 to 2135)
 * and YEARLY (29 February allowed), a day of 1 to 31 for MONTHLY, at least one weekday
 * for a day set, a time of 00:00 to 23:59, and a text of 1 to 32 characters
 */
bool validReminder(const Reminder& reminder);

/**
 * @brief For a new reminder list from the web UI: each new reminder takes the cleared day
 * of the same reminder in the old list (every field and the text the same). A new or
 * changed reminder gets NO_DAY. Each old day is given once.
 * @param newDays must not be oldDays
 */
void carryClearedDays(const Reminder* oldList, const uint16_t* oldDays, uint8_t oldCount,
                      const Reminder* newList, uint16_t* newDays, uint8_t newCount);

/** @brief Days from today to the next day of the reminder, 1 to countdownDays, or 0 */
uint8_t daysToReminder(const Reminder& reminder, uint16_t today);

/** @brief Drops the characters the LED font cannot show: keeps only ASCII 32 to 126 */
void keepFontCharacters(char* text);

/**
 * @brief Writes the text to scroll for a reminder: "12 DAYS TO CHRISTMAS" or
 * "1 DAY TO CHRISTMAS" before its day, "TODAY: CHRISTMAS" on its day for a
 * reminder with a countdown, or the text alone. At most 32 characters of the
 * reminder text are used, and only characters the font can show.
 * @param daysLeft from daysToReminder(), 0 on the reminder's day
 */
void formatReminder(char* buf, size_t size, const Reminder& reminder, uint8_t daysLeft);

/**
 * @class Reminders
 * @brief Decides when reminders beep and which ones show today.
 *
 * A reminder reaches its time like an alarm: when the time passes it, or
 * after a start when it is up to missedSeconds late. It beeps once a day, so
 * a clock that goes back an hour does not beep it again. From its time it
 * shows until it is cleared or the day ends. A reminder found later than that
 * after a start still shows, with no beep.
 */
class Reminders {
 public:
  /**
   * @param table the reminders, in flash on AVR (see FlashTables.h)
   * @param clearedDays one per reminder: the day it was last cleared. Fill
   * them from storage before the first update()
   * constexpr: a global made with constant values needs no start up code.
   */
  constexpr Reminders(const Reminder* table, uint16_t* clearedDays, uint8_t count, uint32_t missedSeconds)
      : table_(table), clearedDays_(clearedDays),
        count_(count < MAX_REMINDERS ? count : MAX_REMINDERS), missedSeconds_(missedSeconds) {}

  /**
   * @brief Call often, for example every 50 ms
   * @return true when a reminder reached its time: beep and scroll
   */
  bool update(bool timeKnown, uint32_t localSeconds);

  /**
   * @brief The time was set by hand: the next update() acts like after a
   * start, and a reminder that beeped today may beep again
   */
  void timeJumped() {
    previousKnown_ = false;
    beeped_ = 0;
  }

  /**
   * @brief A new table, from the web UI. The next update() works out today again. The
   * caller has put the cleared days of the new list in place.
   */
  void setTable(const Reminder* table, uint8_t count) {
    table_ = table;
    count_ = count < MAX_REMINDERS ? count : MAX_REMINDERS;
    today_ = NO_DAY;
    showing_ = 0;  // the bits were for the old list
  }

  /** @brief The reminders that show now, bit 0 for the first one. Set by update() */
  uint8_t showing() const { return showing_; }

  /**
   * @brief Clears the reminders that show, for the rest of the day
   * @return true when a cleared day changed: save the cleared days
   */
  bool clear();

 private:
  void loadTimes(uint8_t index, Reminder* reminder) const;

  const Reminder* table_;
  uint16_t* clearedDays_;
  uint8_t count_;
  uint32_t missedSeconds_;
  uint16_t today_ = NO_DAY;
  uint8_t onToday_ = 0;   // the reminders that fall on today_
  uint8_t showing_ = 0;
  uint8_t beeped_ = 0;    // the reminders that beeped on today_
  uint32_t previousLocal_ = 0;
  bool previousKnown_ = false;
};

#endif // REMINDERS_H
