/**
 * @file Scrolls.cpp
 * @brief What scrolls on the matrix: the date and the info turns, the reminders, the
 * snooze time, the Wi-Fi texts and the message from the web UI
 * @license MIT
 */

#include "Scrolls.h"

#include <Arduino.h>
#include <ClockLogic.h>

#include "Alerts.h"
#include "ClockApi.h"
#include "ClockTime.h"
#include "Display.h"
#include "Gps.h"
#include "Position.h"
#include "Storage.h"
#include "WifiNet.h"

#if HAS_WIFI
#include <Message.h>

static bool formatScrollDue = false;      // the setup page changed 12/24 hour: loop() scrolls the new format
static Message message;                   // the message from the web UI
static bool messageScrolling = false;     // its scroll is on the matrix now
#endif

/** If it stays at 0 satellites, move the antenna closer to a window. */
void scrollWaitingForTime() {
  char text[40];
  formatWaitingForTime(text, sizeof(text), countSatsInView());
  scrollText(text);
}

// ============================================================================
// DATE, MOON AND SATELLITES
// ============================================================================

/** Scrolls the date, for example "SUN 6th DEC 2026". */
static void scrollDate() {
  const DateTimeParts& localTime = localTimeNow();
  char text[20];
  formatDate(text, sizeof(text), localTime.weekday, localTime.day, localTime.month, localTime.year);
  scrollText(text);
}

/** Scrolls the moon phase with the moon picture after it, for example "WAXING GIBBOUS 85%". */
static void scrollMoonPhase() {
  uint16_t phase = moonPhase(utcNow());
  char text[24];
  formatMoonPhase(text, sizeof(text), phase);

  uint8_t moonIcon[MOON_ICON_SIZE];  // not const, see scrollTextAndIcon()
  buildMoonIcon(phase, moonIcon);
  scrollTextAndIcon(text, false, moonIcon);
}

/**
 * Scrolls the satellites in view, for example "12 SATS SEEN". Indoors the GPS often
 * sees satellites without a position fix, so this shows the GPS is fine.
 */
static void scrollSatsSeen() {
  char text[16];
  formatSatsSeen(text, sizeof(text), countSatsInView());
  scrollText(text);
}

/** Scrolls a reminder, for example "12 DAYS TO CHRISTMAS" (see formatReminder()). */
static void scrollReminder(const Reminder& reminder, uint8_t daysLeft) {
  char text[REMINDER_MESSAGE_SIZE];
  formatReminder(text, sizeof(text), reminder, daysLeft);
  scrollText(text);
}

/** A reminder with a countdown shows as "TODAY: CHRISTMAS". */
void scrollTodaysReminders() {
  uint8_t breaks = scrollBreakCount();
  for (uint8_t i = 0; i < reminderCount() && scrollBreakCount() == breaks; i++) {
    if (!reminderShowsToday(i)) continue;
    Reminder reminder;
    copyReminder(i, &reminder);
    scrollReminder(reminder, 0);
  }
}

/**
 * Scrolls the countdowns that are on, for example "12 DAYS TO CHRISTMAS".
 * @return false when no countdown is on
 */
static bool scrollCountdowns() {
  uint16_t today = localSecondsNow() / 86400UL;
  uint8_t breaks = scrollBreakCount();
  bool scrolled = false;
  for (uint8_t i = 0; i < reminderCount() && scrollBreakCount() == breaks; i++) {
    Reminder reminder;
    copyReminder(i, &reminder);
    uint8_t days = daysToReminder(reminder, today);
    if (days == 0) continue;
    scrollReminder(reminder, days);
    scrolled = true;
  }
  return scrolled;
}

#if ENABLE_SUN_TIMES
/**
 * Scrolls today's sunrise and sunset, for example "SUNRISE 06:29 SUNSET 17:52".
 * @return false when there is no position yet
 */
static bool scrollSunTimes() {
  const SunTimes* sun = todaysSun();
  if (!sun) return false;
  char text[28];
  formatSunTimes(text, sizeof(text), *sun, clockIs24Hour());
  scrollText(text);
  return true;
}
#else
static bool scrollSunTimes() { return false; }
#endif

/**
 * Called every DATE_DISPLAY_INTERVAL_MS: the date and today's reminders, then one of
 * these in turn: the moon phase, sunrise and sunset, the satellites in view or the
 * countdowns. Stops when an alarm or a reminder starts, so it shows at once.
 */
void scrollDateAndInfo() {
  uint8_t breaks = scrollBreakCount();
  updateLocalTime();
  scrollDate();
  if (scrollBreakCount() != breaks) return;
  scrollTodaysReminders();
  if (scrollBreakCount() != breaks) return;

  // 0 the moon, 1 sunrise and sunset, 2 the satellites, 3 the countdowns. A turn with
  // nothing to show passes to the next one. The moon and the satellites always show,
  // so this ends within 4 tries.
  static uint8_t turn = 3;  // the first turn is the moon
  for (uint8_t tries = 0; tries < 4; tries++) {
    turn = (turn + 1) % 4;
    if (turn == 0) {
      scrollMoonPhase();
      return;
    }
    if (turn == 1 && scrollSunTimes()) return;
    if (turn == 2) {
      scrollSatsSeen();
      return;
    }
    if (turn == 3 && scrollCountdowns()) return;
  }
}

void scrollSnoozeTime() {
  DateTimeParts at = dateTimeFromSeconds(localSecondsNow() + snoozeLeftMs(millis()) / 1000);
  char text[16];
  formatSnooze(text, sizeof(text), at.hour, at.minute, clockIs24Hour());
  scrollText(text);
}

void scrollWelcome() {
  #if HAS_WIFI
  const char* welcome = storageSettings()->welcomeText;
  if (welcome[0] != '\0') scrollText(welcome);
  #else
  scrollText(F(WELCOME_MESSAGE));
  #endif
}

#if HAS_WIFI
/**
 * Scrolls the Wi-Fi texts: the hotspot name and password when it opens, the address
 * after joining, the answer to the 5 second hold, and the new time format from the
 * setup page. They wait while an alarm rings.
 * @return true when something scrolled
 */
bool scrollWifiTexts(PressAction action) {
  if (alarmRinging()) return false;
  bool scrolled = false;
  char text[72];
  if (action == ACTION_SHOW_ADDRESS) {
    netStatusText(text, sizeof(text));
    scrollText(text);
    scrolled = true;
  }
  if (netTakeScroll(text, sizeof(text))) {
    scrollText(text);
    scrolled = true;
  }
  if (formatScrollDue) {
    formatScrollDue = false;
    scrollText(clockIs24Hour() ? F("24H FORMAT") : F("12H FORMAT"));
    scrolled = true;
  }
  return scrolled;
}

void scrollFormatLater() {
  formatScrollDue = true;
}

/** Called from loop() when no alarm rings and no reminder waits. */
void showMessage() {
  if (!message.due(millis())) return;
  char text[REMINDER_TEXT_SIZE];
  memcpy(text, message.text(), sizeof(text));  // the web UI may change the message during the scroll
  bool beep;
  uint8_t id = message.started(&beep);
  if (beep) playSound(SOUND_MESSAGE, millis());
  uint8_t breaks = scrollBreakCount();
  messageScrolling = true;
  scrollText(text);
  messageScrolling = false;
  message.ended(id, scrollBreakCount() != breaks, millis());
}

bool messageShowing() {
  return message.showing();
}

void clockShowMessage(const char* text, uint8_t minutes) {
  message.show(text, minutes, millis());
  if (messageScrolling) stopScroll();  // the old one stops, the new one starts
  debugLine(F("MESSAGE"));
}

void clockStopMessage() {
  message.stop();
  if (messageScrolling) stopScroll();
}

const char* messageText() {
  return message.text();
}

void messageFillView(StateView* view, uint32_t nowMs) {
  view->message = message.showing() ? message.text() : nullptr;
  view->messageLeft = message.secondsLeft(nowMs);
}
#endif
