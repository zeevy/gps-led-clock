/**
 * @file Rules.cpp
 * @brief The rule table (see Rules.h)
 *
 * @license MIT
 */

#include "Rules.h"

static Show showFor(const EventState& state) {
  if (state.alarmRinging) return SHOW_ALARM;
  if (state.reminderDue) return SHOW_REMINDER;
  if (state.messageShowing) return SHOW_MESSAGE;
  if (state.infoDue) return SHOW_INFO;
  return SHOW_CLOCK;
}

static PressAction shortPressAction(const EventState& state) {
  if (state.alarmRinging) return ACTION_SNOOZE_ALARM;
  if (state.alarmSnoozed) return ACTION_SHOW_SNOOZE;
  if (state.messageShowing) return ACTION_STOP_MESSAGE;
  if (state.remindersToday) return ACTION_CLEAR_REMINDERS;
  return ACTION_SCROLL_INFO;
}

RuleResult rulesFor(const EventState& state, ButtonEvent button) {
  bool alarmActive = state.alarmRinging || state.alarmSnoozed;

  RuleResult result;
  result.show = showFor(state);
  result.playChime = state.chimeDue && !state.alarmRinging && !state.reminderDue && !state.messageShowing;
  result.holdSound = SOUND_NONE;
  result.action = ACTION_NONE;

  switch (button) {
    case BUTTON_HELD_2S:
      if (alarmActive) result.holdSound = SOUND_BEEP;
      break;
    case BUTTON_HELD_5S:
      if (state.hasWifi) result.holdSound = SOUND_DOUBLE_BEEP;
      break;
    case BUTTON_SHORT_PRESS:
      result.action = shortPressAction(state);
      break;
    case BUTTON_HOLD_2S:
      if (alarmActive) result.action = ACTION_STOP_ALARM;
      break;
    case BUTTON_HOLD_5S:
    case BUTTON_HOLD_10S:
      if (state.hasWifi) {
        result.action = button == BUTTON_HOLD_5S ? ACTION_SHOW_ADDRESS : ACTION_OPEN_HOTSPOT;
      } else if (alarmActive) {
        result.action = ACTION_STOP_ALARM;  // with no Wi-Fi a longer hold has nothing else to do
      }
      break;
    default:
      break;
  }
  return result;
}
