/**
 * @file Alerts.cpp
 * @brief The alarms, the reminders, the hourly chime, the button and the buzzer
 * @license MIT
 */

#include "Alerts.h"

#include <Arduino.h>
#include <Button.h>

#include "ClockApi.h"
#include "ClockTime.h"
#include "Display.h"
#include "Scrolls.h"
#include "Storage.h"
#include "WifiNet.h"

const unsigned long EVENT_CHECK_MS = 50;        // Alarms and the chime are checked this often

constexpr EventTimes EVENT_TIMES = { ALARM_SNOOZE_MS, ALARM_AUTO_STOP_MS, ALARM_MISSED_MINUTES * 60UL };

#if HAS_WIFI
// The alarms of the settings, with no days for one switched off (useEventLists())
static AlarmSetting activeAlarms[MAX_ALARMS];
static AlarmState alarmStates[MAX_ALARMS];
static TimedEvents events(activeAlarms, alarmStates, 0, EVENT_TIMES, ENABLE_HOURLY_CHIME, NIGHT_START_HOUR, NIGHT_END_HOUR);
#else
static AlarmState alarmStates[ALARM_COUNT > 0 ? ALARM_COUNT : 1];
static TimedEvents events(ALARMS, alarmStates, ALARM_COUNT, EVENT_TIMES, ENABLE_HOURLY_CHIME,
                   NIGHT_START_HOUR, NIGHT_END_HOUR);
#endif
static Button button;
static SoundPlayer sound;
static PressAction pendingAction = ACTION_NONE;  // A press that needs a scroll; loop() does it

#if HAS_WIFI
static uint16_t reminderClearedDays[MAX_REMINDERS];
static Reminders reminders(nullptr, reminderClearedDays, 0, ALARM_MISSED_MINUTES * 60UL);  // the table comes from the settings
#else
static uint16_t reminderClearedDays[REMINDER_COUNT > 0 ? REMINDER_COUNT : 1];
static Reminders reminders(REMINDERS, reminderClearedDays, REMINDER_COUNT, ALARM_MISSED_MINUTES * 60UL);
#endif
static bool reminderScrollDue = false;  // A reminder reached its time: loop() beeps and scrolls it

#if HAS_WIFI
static inline const Reminder* reminderTable() { return storageSettings()->reminders; }
#else
static inline const Reminder* reminderTable() { return REMINDERS; }
#endif

/**
 * Reads the day each alarm was last stopped and each reminder last cleared, so a
 * restart does not ring or show them again.
 */
void loadEventDays() {
  readEventDays(alarmStates, reminderClearedDays);
}

/**
 * Saves the days of loadEventDays(). Called only when one changed. Saved at once, so
 * a power cut right after does not ring or show it again.
 */
static void saveEventDays() {
  if (testTimeOn()) return;  // a stop or clear under a test time must not hide the real one on that day
  writeEventDays(alarmStates, reminderClearedDays);
}

bool alarmRinging() {
  return events.ringing();
}

uint32_t snoozeLeftMs(uint32_t nowMs) {
  return events.snoozeLeftMs(nowMs);
}

PressAction takePendingAction() {
  PressAction action = pendingAction;
  pendingAction = ACTION_NONE;
  return action;
}

bool takeReminderBeep() {
  if (!reminderScrollDue || events.ringing()) return false;
  reminderScrollDue = false;
  sound.play(SOUND_REMINDER, millis());
  return true;
}

#if HAS_WIFI
bool reminderWaiting() {
  return reminderScrollDue;
}
#endif

void playSound(SoundId id, uint32_t nowMs) {
  sound.play(id, nowMs);
}

bool reminderShowsToday(uint8_t i) {
  return reminders.showing() & (1 << i);
}

void copyReminder(uint8_t i, Reminder* reminder) {
  copyFromFlash(reminder, &reminderTable()[i], sizeof(*reminder));
}

void alarmsTimeJumped() {
  events.timeJumped();
}

void remindersTimeJumped() {
  reminders.timeJumped();
}

void clearEventsForTest() {
  for (uint8_t i = 0; i < alarmCount(); i++) alarmStates[i] = AlarmState();
  for (uint8_t i = 0; i < reminderCount(); i++) reminderClearedDays[i] = NO_DAY;
  reminders.timeJumped();
}

/** Does what the rules made of a press. A press that needs a scroll is left in pendingAction for loop(). */
static void runPressAction(PressAction action, uint32_t now) {
  switch (action) {
    #if HAS_WIFI
    case ACTION_STOP_MESSAGE:
      clockStopMessage();
      debugLine(F("MESSAGE STOPPED"));
      break;
    #endif
    case ACTION_SNOOZE_ALARM:
      events.snooze(now);
      debugLine(F("ALARM SNOOZED"));
      break;
    case ACTION_STOP_ALARM:
      if (events.stop()) saveEventDays();
      debugLine(F("ALARM STOPPED"));
      break;
    case ACTION_CLEAR_REMINDERS:
      if (reminderCount() > 0 && reminders.clear()) saveEventDays();
      reminderScrollDue = false;
      stopScroll();  // stops the reminder scroll
      debugLine(F("REMINDERS CLEARED"));
      break;
    case ACTION_SHOW_SNOOZE:
    case ACTION_SCROLL_INFO:
      pendingAction = action;
      break;
    #if HAS_WIFI
    case ACTION_SHOW_ADDRESS:
      netWake(now);
      pendingAction = action;
      break;
    case ACTION_OPEN_HOTSPOT:
      netOpenHotspot(now);
      debugLine(F("HOTSPOT ASKED"));
      break;
    #endif
    default:
      break;
  }
}

/** The alarm sound plays while an alarm rings, and pauses while the button is down. The buzzer follows the sound. */
static void updateSound(uint32_t now) {
  bool alarmSound = events.ringing() && !button.isDown();
  if (alarmSound && sound.sound() == SOUND_NONE) {
    sound.play(SOUND_ALARM, now);
  } else if (!alarmSound && sound.sound() == SOUND_ALARM) {
    sound.stop();
  }

  if (sound.update(now)) buzzerTone(sound.frequency());
}

/**
 * Called from serviceEvents() about every millisecond. A press that needs a scroll is
 * left in pendingAction for loop().
 */
void updateAlerts(uint32_t now) {
  ButtonEvent press = button.update(digitalRead(buttonPin()) == LOW, now);

  static uint32_t lastCheckMs = 0;
  uint8_t happened = 0;
  bool reminderDue = false;
  if (now - lastCheckMs >= EVENT_CHECK_MS) {
    lastCheckMs = now;
    uint32_t local = localSecondsNow();
    happened = events.update(timeIsValid(), local, now);
    // No reminder code on the Nano without reminders. The Wi-Fi boards run it with an empty
    // list too, so a reminder added later knows the time and does not beep for a time passed.
    if (HAS_WIFI || reminderCount() > 0) reminderDue = reminders.update(timeIsValid(), local);
  }
  if (happened & EVENT_ALARM_STARTED) {
    debugLine(F("ALARM RINGS"));
    stopScroll();
  }
  if (reminderDue) {
    debugLine(F("REMINDER"));
    reminderScrollDue = true;
    stopScroll();
  }
  if (happened & EVENT_ALARM_DONE) {
    debugLine(F("ALARM STOPPED BY ITSELF"));
    saveEventDays();
  }

  EventState state;
  state.alarmRinging = events.ringing();
  state.alarmSnoozed = events.snoozed();
  state.reminderDue = reminderDue;
  state.remindersToday = reminderCount() > 0 && reminders.showing() != 0;
  state.messageShowing = messageShowing();
  state.chimeDue = happened & EVENT_CHIME;
  state.hasWifi = HAS_WIFI;
  RuleResult rules = rulesFor(state, press);

  if (rules.holdSound != SOUND_NONE) {
    sound.play(rules.holdSound, now);
  } else if (rules.playChime) {
    debugLine(F("CHIME"));
    sound.play(SOUND_CHIME, now);
  }

  runPressAction(rules.action, now);
  updateSound(now);
}

#if HAS_WIFI
/** Gives the alarm and reminder lists of the settings to the event code. */
void useEventLists() {
  const Settings& settings = *storageSettings();
  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    activeAlarms[i] = settings.alarms[i];
    if (activeAlarms[i].days & ALARM_OFF) activeAlarms[i].days = 0;  // switched off: never due
  }
  events.setCount(settings.alarmCount);
  reminders.setTable(settings.reminders, settings.reminderCount);
}

void chimeFromSettings() {
  events.setChime(storageSettings()->hourlyChime, nightStartHour(), nightEndHour());
}

void clockSetAlarms(const AlarmSetting* list, uint8_t count) {
  Settings& settings = *storageSettings();
  // The live states and the saved days are carried apart: a stop under a test time is not saved
  AlarmState live[MAX_ALARMS], saved[MAX_ALARMS], savedNew[MAX_ALARMS];
  for (uint8_t i = 0; i < MAX_ALARMS; i++) saved[i].doneDay = settings.alarmDoneDays[i];
  carryAlarmStates(settings.alarms, alarmStates, settings.alarmCount, list, live, count);
  carryAlarmStates(settings.alarms, saved, settings.alarmCount, list, savedNew, count);
  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    alarmStates[i] = i < count ? live[i] : AlarmState();
    settings.alarmDoneDays[i] = i < count ? savedNew[i].doneDay : NO_DAY;
    settings.alarms[i] = i < count ? list[i] : AlarmSetting();
  }
  settings.alarmCount = count;
  useEventLists();
  settingsChanged();
}

void clockSetReminders(const Reminder* list, uint8_t count) {
  Settings& settings = *storageSettings();
  // As clockSetAlarms(): a clear under a test time is not saved
  uint16_t live[MAX_REMINDERS], saved[MAX_REMINDERS];
  carryClearedDays(settings.reminders, reminderClearedDays, settings.reminderCount, list, live, count);
  carryClearedDays(settings.reminders, settings.reminderClearedDays, settings.reminderCount, list, saved, count);
  for (uint8_t i = 0; i < MAX_REMINDERS; i++) {
    reminderClearedDays[i] = i < count ? live[i] : NO_DAY;
    settings.reminderClearedDays[i] = i < count ? saved[i] : NO_DAY;
    settings.reminders[i] = i < count ? list[i] : Reminder();
  }
  settings.reminderCount = count;
  useEventLists();
  settingsChanged();
}

void stopAlarmFromHomeAssistant() {
  if (events.ringing() || events.snoozed()) {
    if (events.stop()) saveEventDays();
    debugLine(F("ALARM STOPPED BY HOME ASSISTANT"));
  }
}

void alarmsFillView(StateView* view) {
  NextAlarm next;
  view->hasAlarm = timeIsValid() && nextAlarm(activeAlarms, alarmStates, alarmCount(), localSecondsNow(), &next);
  if (view->hasAlarm) {
    view->alarmHour = next.hour;
    view->alarmMinute = next.minute;
    view->alarmDays = next.daysAhead;
  }
  view->ring = events.ringing() ? RING_RINGING : events.snoozed() ? RING_SNOOZED : RING_IDLE;
}
#endif
