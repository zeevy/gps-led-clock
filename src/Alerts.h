/**
 * @file Alerts.h
 * @brief The alarms, the reminders, the hourly chime, the button and the buzzer
 *
 * The rules for a press are in lib/ClockLogic/Rules.h.
 *
 * @license MIT
 */

#ifndef ALERTS_H
#define ALERTS_H

#include <Rules.h>
#include <Sound.h>

#include "ClockSetup.h"

#if HAS_WIFI
#include <WebJson.h>
#endif

/** @brief Runs the button, the alarms, the reminders, the chime and the buzzer. Call it often. */
void updateAlerts(uint32_t nowMs);

/** @brief Reads the day each alarm was last stopped and each reminder last cleared */
void loadEventDays();


/** @brief An alarm rings now */
bool alarmRinging();

/** @brief How long a snoozed alarm still waits */
uint32_t snoozeLeftMs(uint32_t nowMs);

/** @brief The press that needs a scroll, for loop(). ACTION_NONE when there is none. */
PressAction takePendingAction();

/**
 * @brief A reminder reached its time and no alarm rings: the reminder beep starts, and
 * loop() scrolls the reminders.
 */
bool takeReminderBeep();

/** @brief Plays a sound */
void playSound(SoundId sound, uint32_t nowMs);

/** @brief Reminder i shows today */
bool reminderShowsToday(uint8_t i);

/** @brief Copies reminder i out of the table */
void copyReminder(uint8_t i, Reminder* reminder);

/** @brief Alarms passed by a time jump do not ring, as after a start */
void alarmsTimeJumped();

/** @brief Reminders passed by a time jump do not beep */
void remindersTimeJumped();

/** @brief A test time starts with no alarm ringing or done and no reminder cleared */
void clearEventsForTest();

#if HAS_WIFI
/** @brief A reminder waits to beep and scroll */
bool reminderWaiting();

/** @brief Gives the alarm and reminder lists of the settings to the event code */
void useEventLists();

/** @brief The chime follows the settings */
void chimeFromSettings();


/** @brief Home Assistant stops a ringing or snoozed alarm */
void stopAlarmFromHomeAssistant();

/** @brief The alarm part of the web UI state */
void alarmsFillView(StateView* view);
#endif

#endif // ALERTS_H
