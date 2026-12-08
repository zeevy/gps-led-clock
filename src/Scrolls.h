/**
 * @file Scrolls.h
 * @brief What scrolls on the matrix: the date and the info turns, the reminders, the
 * snooze time, the Wi-Fi texts and the message from the web UI
 *
 * @license MIT
 */

#ifndef SCROLLS_H
#define SCROLLS_H

#include <Rules.h>

#include "ClockSetup.h"

#if HAS_WIFI
#include <WebJson.h>
#endif

/** @brief Scrolls while the GPS sends data but has no time yet, for example "WAITING FOR GPS TIME  11 SATS SEEN" */
void scrollWaitingForTime();

/** @brief Scrolls the reminders that show today */
void scrollTodaysReminders();

/** @brief The date and today's reminders, then the next info turn: the moon, the sun, the satellites or the countdowns */
void scrollDateAndInfo();

/** @brief Scrolls when a snoozed alarm rings again, for example "SNOOZE 06:39" */
void scrollSnoozeTime();

/** @brief The welcome text at start up */
void scrollWelcome();

#if HAS_WIFI
/** @brief Scrolls the Wi-Fi texts and the new time format. True when something scrolled. */
bool scrollWifiTexts(PressAction action);

/** @brief The time format changed: the next scrollWifiTexts() shows the new one */
void scrollFormatLater();

/** @brief Beeps and scrolls the message when it is due */
void showMessage();

/** @brief A message from the web UI shows or waits to */
bool messageShowing();


/** @brief The message text, "" when none shows */
const char* messageText();

/** @brief The message part of the web UI state */
void messageFillView(StateView* view, uint32_t nowMs);
#else
constexpr bool messageShowing() { return false; }
#endif

#endif // SCROLLS_H
