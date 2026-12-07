/**
 * @file Reminders.cpp
 * @brief Reminders and countdowns (see Reminders.h)
 *
 * @license MIT
 */

#include "Reminders.h"

#include <stdio.h>
#include <string.h>

#include "ClockLogic.h"
#include "FlashTables.h"

static const uint32_t SECONDS_PER_DAY = 86400UL;

// The day of a date. A day past the end of a shorter month moves to its last day.
static uint16_t dayOfDate(uint16_t year, uint8_t month, uint8_t day) {
  uint8_t last = daysInMonth(year, month);
  return secondsSince2000(year, month, day < last ? day : last, 0, 0, 0) / SECONDS_PER_DAY;
}

bool validReminder(const Reminder& reminder) {
  if (reminder.hour > 23 || reminder.minute > 59) return false;
  size_t length = strnlen(reminder.text, REMINDER_TEXT_SIZE);
  if (length == 0 || length == REMINDER_TEXT_SIZE) return false;
  switch (reminder.repeat) {
    case ONCE:
      return reminder.year >= 2024 && reminder.year <= 2135 && reminder.month >= 1 && reminder.month <= 12 &&
             reminder.day >= 1 && reminder.day <= daysInMonth(reminder.year, reminder.month);
    case YEARLY:
      return reminder.month >= 1 && reminder.month <= 12 && reminder.day >= 1 &&
             reminder.day <= daysInMonth(2000, reminder.month);  // a leap year, so 29 February is fine
    case MONTHLY:
      return reminder.day >= 1 && reminder.day <= 31;
    default:
      return reminder.repeat >= 1 && reminder.repeat <= EVERY_DAY;
  }
}

static bool sameReminder(const Reminder& a, const Reminder& b) {
  return a.repeat == b.repeat && a.year == b.year && a.day == b.day && a.month == b.month && a.hour == b.hour &&
         a.minute == b.minute && a.countdownDays == b.countdownDays &&
         strncmp(a.text, b.text, REMINDER_TEXT_SIZE) == 0;
}

void carryClearedDays(const Reminder* oldList, const uint16_t* oldDays, uint8_t oldCount,
                      const Reminder* newList, uint16_t* newDays, uint8_t newCount) {
  uint16_t given = 0;  // bit j: old day j went to a new reminder already
  for (uint8_t i = 0; i < newCount; i++) {
    newDays[i] = NO_DAY;
    for (uint8_t j = 0; j < oldCount; j++) {
      if (!(given & (1u << j)) && sameReminder(newList[i], oldList[j])) {
        newDays[i] = oldDays[j];
        given |= 1u << j;
        break;
      }
    }
  }
}

uint16_t nextReminderDay(const Reminder& reminder, uint16_t from) {
  if (reminder.repeat < ONCE) {
    for (uint8_t i = 0; i < 7; i++) {
      if (reminder.repeat & (1 << weekdayOf(from + i))) return from + i;
    }
    return NO_DAY;  // no day set
  }

  bool monthly = reminder.repeat == MONTHLY;
  if (reminder.repeat > YEARLY || reminder.day < 1 || reminder.day > 31 ||
      (!monthly && (reminder.month < 1 || reminder.month > 12))) {
    return NO_DAY;
  }
  if (reminder.repeat == ONCE) {
    if (reminder.year < 2000 || reminder.year > 2135) return NO_DAY;  // secondsSince2000() range
    uint16_t day = dayOfDate(reminder.year, reminder.month, reminder.day);
    return day >= from ? day : NO_DAY;
  }

  DateTimeParts date = dateTimeFromSeconds(from * SECONDS_PER_DAY);
  if (monthly) {
    uint16_t day = dayOfDate(date.year, date.month, reminder.day);
    if (day >= from) return day;
    return date.month == 12 ? dayOfDate(date.year + 1, 1, reminder.day)
                            : dayOfDate(date.year, date.month + 1, reminder.day);
  }
  uint16_t day = dayOfDate(date.year, reminder.month, reminder.day);  // YEARLY
  return day >= from ? day : dayOfDate(date.year + 1, reminder.month, reminder.day);
}

uint8_t daysToReminder(const Reminder& reminder, uint16_t today) {
  uint16_t next = nextReminderDay(reminder, today + 1);
  if (next == NO_DAY) return 0;
  uint16_t days = next - today;
  return days <= reminder.countdownDays ? days : 0;
}

void keepFontCharacters(char* text) {
  char* out = text;
  for (const char* in = text; *in != '\0'; in++) {
    unsigned char c = *in;
    if (c >= ' ' && c <= '~') *out++ = *in;
  }
  *out = '\0';
}

void formatReminder(char* buf, size_t size, const Reminder& reminder, uint8_t daysLeft) {
  if (daysLeft > 0) {
    snprintf(buf, size, "%u DAY%s TO ", (unsigned)daysLeft, daysLeft == 1 ? "" : "S");
  } else {
    snprintf(buf, size, "%s", reminder.countdownDays > 0 ? "TODAY: " : "");
  }
  // A config text that was too long for the field has no end mark, so stop at 32
  size_t at = strlen(buf);
  for (uint8_t i = 0; i < REMINDER_TEXT_SIZE - 1 && reminder.text[i] != '\0' && at + 1 < size; i++) {
    buf[at++] = reminder.text[i];
  }
  buf[at] = '\0';
  keepFontCharacters(buf);
}

Reminders::Reminders(const Reminder* table, uint16_t* clearedDays, uint8_t count, uint32_t missedSeconds)
    : table_(table), clearedDays_(clearedDays),
      count_(count < MAX_REMINDERS ? count : MAX_REMINDERS), missedSeconds_(missedSeconds) {}

// Copies all but the text from flash. The text is not needed to work out the times.
void Reminders::loadTimes(uint8_t index, Reminder* reminder) const {
  copyFromFlash(reminder, &table_[index], offsetof(Reminder, text));
}

bool Reminders::update(bool timeKnown, uint32_t localSeconds) {
  if (!timeKnown) {
    previousKnown_ = false;
    showing_ = 0;
    return false;
  }

  uint16_t today = localSeconds / SECONDS_PER_DAY;
  Reminder reminder;
  if (today != today_) {
    // Once a day, because the date maths is too slow for every update on the Nano
    today_ = today;
    onToday_ = 0;
    beeped_ = 0;
    for (uint8_t i = 0; i < count_; i++) {
      loadTimes(i, &reminder);
      if (nextReminderDay(reminder, today) == today) onToday_ |= 1 << i;
    }
  }

  bool started = false;
  showing_ = 0;
  for (uint8_t i = 0; i < count_; i++) {
    if (!(onToday_ & (1 << i)) || clearedDays_[i] == today) continue;
    loadTimes(i, &reminder);
    uint32_t at = today * SECONDS_PER_DAY + reminder.hour * 3600UL + reminder.minute * 60UL;
    if (at > localSeconds) continue;
    showing_ |= 1 << i;
    if (beeped_ & (1 << i)) continue;
    if (previousKnown_ ? previousLocal_ < at : localSeconds - at < missedSeconds_) {
      beeped_ |= 1 << i;
      started = true;
    }
  }

  previousLocal_ = localSeconds;
  previousKnown_ = true;
  return started;
}

bool Reminders::clear() {
  bool changed = false;
  for (uint8_t i = 0; i < count_; i++) {
    if (showing_ & (1 << i)) {
      clearedDays_[i] = today_;
      changed = true;
    }
  }
  showing_ = 0;
  return changed;
}
