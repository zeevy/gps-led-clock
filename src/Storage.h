/**
 * @file Storage.h
 * @brief What the clock keeps over a restart, and the values the web UI changes
 *
 * The Nano keeps a few fixed places in its EEPROM. The Wi-Fi boards keep everything
 * except the time format in one settings struct (lib/WifiLogic/Settings.h).
 *
 * @license MIT
 */

#ifndef STORAGE_H
#define STORAGE_H

#include "ClockSetup.h"

/** A GPS position */
struct Position {
  float latitude;
  float longitude;
};

/** @brief The saved time format: true for 24 hour */
bool readTimeFormat();

/** @brief Writes the time format. The next storageCommit() saves it. */
void writeTimeFormat(bool is24Hour);

/** @brief Reads the day each alarm was last stopped and each reminder last cleared */
void readEventDays(AlarmState* alarms, uint16_t* reminderDays);

/** @brief Saves those days at once */
void writeEventDays(const AlarmState* alarms, const uint16_t* reminderDays);

#if USE_SUN
/** @brief Reads the saved position. A blank EEPROM reads as NAN, which means no position yet. */
void readPosition(Position* position);

/** @brief Saves the position: at once on the Nano, with the settings on the Wi-Fi boards */
void writePosition(const Position& position);
#endif

#if HAS_WIFI
/** @brief The saved settings. wifiBegin() hands them to the Wi-Fi files. */
Settings* storageSettings();

/** @brief Reads the settings. Blank bytes give the config.h values. */
void loadSettings();

/** @brief Saves a waiting change once its delay has passed. Call it often. */
void saveSettingsWhenDue(uint32_t nowMs);

struct SystemView;
/** @brief The settings writes for the System screen: the last one failed, and how many failed */
void storageSaveView(SystemView* view);

// The values the web UI changes
uint8_t alarmCount();
uint8_t reminderCount();
uint8_t dayBrightness();
uint8_t nightBrightness();
uint8_t brightnessMode();
uint8_t nightStartHour();
uint8_t nightEndHour();
uint32_t infoEveryMs();
#else
/**
 * @brief Counts this start. True when POWER_CYCLE_THRESHOLD starts in a row were cut
 * short: then the counter is back at 0 and the time format should switch.
 */
bool countShortStart();

/** @brief This start was not cut short: the counter goes back to 0 */
void startNotCutShort();

// The config.h values
constexpr uint8_t alarmCount() { return ALARM_COUNT; }
constexpr uint8_t reminderCount() { return REMINDER_COUNT; }
inline uint8_t dayBrightness() { return LED_BRIGHTNESS_HIGH; }
inline uint8_t nightBrightness() { return LED_BRIGHTNESS_LOW; }
inline uint8_t brightnessMode() { return BRIGHTNESS_MODE; }
inline uint8_t nightStartHour() { return NIGHT_START_HOUR; }
inline uint8_t nightEndHour() { return NIGHT_END_HOUR; }
inline uint32_t infoEveryMs() { return DATE_DISPLAY_INTERVAL_MS; }
#endif

#endif // STORAGE_H
