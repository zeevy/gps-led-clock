/**
 * @file ClockSetup.h
 * @brief The switches and the lists made from config.h, for every file of the clock
 *
 * A table here is built only into the file that uses it. Use each one from one file
 * only, so the Nano keeps one copy.
 *
 * @license MIT
 */

#ifndef CLOCK_SETUP_H
#define CLOCK_SETUP_H

#include <Events.h>
#include <FlashTables.h>
#include <Reminders.h>

#include "config.h"
#include "board.h"

#if HAS_WIFI
#include <Settings.h>
#endif

// The sun and light sensor code is left out when nothing uses it. The Wi-Fi boards
// always have both, because the brightness mode can change in the web UI.
#define USE_SUN (ENABLE_SUN_TIMES || BRIGHTNESS_MODE == BRIGHTNESS_SUN || HAS_WIFI)
#define USE_LDR (BRIGHTNESS_MODE == BRIGHTNESS_LDR || HAS_WIFI)

#if HAS_WIFI
const uint8_t MAX_ALARMS = SETTINGS_MAX_ALARMS;
static_assert(MAX_REMINDERS == SETTINGS_MAX_REMINDERS, "Settings.h: make room for every reminder");
#else
const long UTC_OFFSET_SECONDS = (TIMEZONE_OFFSET_HOURS * 60L + TIMEZONE_OFFSET_MINUTES) * 60L;
const uint8_t MAX_ALARMS = 4;
#endif

// Alarms from config.h. On the Wi-Fi boards these are only the first list: after that
// the web UI keeps the list in the settings.
#ifdef ALARM_LIST
const AlarmSetting ALARMS[] = { ALARM_LIST };
const uint8_t ALARM_COUNT = sizeof(ALARMS) / sizeof(ALARMS[0]);
#else
const AlarmSetting* const ALARMS = nullptr;
const uint8_t ALARM_COUNT = 0;
#endif
static_assert(ALARM_COUNT <= MAX_ALARMS, "config.h: ALARM_LIST has room for 4 alarms, 8 on the Wi-Fi boards");

// Reminders from config.h, kept in flash
#ifdef REMINDER_LIST
const Reminder REMINDERS[] IN_FLASH = { REMINDER_LIST };
const uint8_t REMINDER_COUNT = sizeof(REMINDERS) / sizeof(REMINDERS[0]);
#else
const Reminder* const REMINDERS = nullptr;
const uint8_t REMINDER_COUNT = 0;
#endif
static_assert(REMINDER_COUNT <= MAX_REMINDERS, "config.h: REMINDER_LIST has room for 8 reminders");

#endif // CLOCK_SETUP_H
