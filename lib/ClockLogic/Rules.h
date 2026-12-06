/**
 * @file Rules.h
 * @brief Which event wins, and what a button press does (the rule table in issue #26)
 *
 * Who wins, top first: a ringing alarm, a reminder at its time, a message,
 * the hourly chime, the info scroll, the clock. A press acts on one thing
 * only, the first match in the table in rulesFor().
 *
 * @license MIT
 */

#ifndef RULES_H
#define RULES_H

#include <stdint.h>

#include "Button.h"
#include "Sound.h"

/** @brief What the matrix shows, lowest first */
enum Show : uint8_t {
  SHOW_CLOCK,
  SHOW_INFO,
  SHOW_MESSAGE,
  SHOW_REMINDER,
  SHOW_ALARM,
};

/** @brief What a button press does */
enum PressAction : uint8_t {
  ACTION_NONE,
  ACTION_SNOOZE_ALARM,     // short press while an alarm rings
  ACTION_SHOW_SNOOZE,      // short press while snoozed: scroll "SNOOZE 06:39"
  ACTION_STOP_MESSAGE,     // short press while a message shows
  ACTION_CLEAR_REMINDERS,  // short press while today's reminders show
  ACTION_SCROLL_INFO,      // short press with nothing else going on
  ACTION_STOP_ALARM,       // 2 s hold, or any longer hold with no Wi-Fi: the alarm is done for today, ringing or snoozed
  ACTION_SHOW_ADDRESS,     // 5 s hold, Wi-Fi boards: scroll the IP address and the PIN
  ACTION_OPEN_HOTSPOT,     // 10 s hold, Wi-Fi boards: open the setup hotspot
};

/** @brief What is going on now */
struct EventState {
  bool alarmRinging = false;
  bool alarmSnoozed = false;
  bool reminderDue = false;     // a reminder is at its time: beep and scroll
  bool remindersToday = false;  // reminders of today still show with the date
  bool messageShowing = false;
  bool chimeDue = false;        // a new hour just started
  bool infoDue = false;         // time for the info scroll
  bool hasWifi = false;
};

/** @brief What to do now */
struct RuleResult {
  Show show;
  bool playChime;     // false when an alarm, a reminder or a message sounds in this minute
  SoundId holdSound;  // the beep for a HELD event, or SOUND_NONE when letting go would do nothing
  PressAction action;
};

/**
 * @brief Applies the rule table
 * @param state what is going on now
 * @param button the button event of this moment, or BUTTON_NONE
 */
RuleResult rulesFor(const EventState& state, ButtonEvent button);

#endif // RULES_H
