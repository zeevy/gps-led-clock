/**
 * @file Storage.cpp
 * @brief What the clock keeps over a restart, and the values the web UI changes
 * @license MIT
 */

#include "Storage.h"

#include <Arduino.h>
#include <EEPROM.h>
#include <ClockLogic.h>

#include "ClockApi.h"

#if HAS_WIFI
#include <Message.h>
#include <SaveTimer.h>
#endif

// EEPROM layout (board.h STORAGE_SIZE must cover it)
const int EEPROM_TIME_FORMAT_ADDR = 0;    // 1 byte: 1 = 24 hour, anything else = 12 hour
#if HAS_WIFI
// The Wi-Fi boards keep everything else in one settings struct (lib/WifiLogic/Settings.h).
// They have no start counter: the setup page switches 12/24 hour.
const int EEPROM_SETTINGS_ADDR = 16;
static_assert(EEPROM_SETTINGS_ADDR + sizeof(Settings) <= STORAGE_SIZE, "board.h: STORAGE_SIZE is too small");
#else
const int EEPROM_POWER_CYCLE_ADDR = 1;    // 4 bytes: starts in a row that were cut short
const uint32_t POWER_CYCLE_THRESHOLD = 5; // After this many cut short starts, the next start switches 12/24 hour
const int EEPROM_ALARM_DONE_ADDR = 16;    // 2 bytes per alarm: the local day it was last stopped
const int EEPROM_REMINDER_CLEARED_ADDR = EEPROM_ALARM_DONE_ADDR + 2 * MAX_ALARMS;  // 2 bytes per reminder: the local day it was last cleared
const int EEPROM_POSITION_ADDR = EEPROM_REMINDER_CLEARED_ADDR + 2 * MAX_REMINDERS;  // 8 bytes: the latitude and longitude, 2 floats (see Position)
static_assert(EEPROM_POSITION_ADDR + 8 <= STORAGE_SIZE, "board.h: STORAGE_SIZE is too small");
#endif

#if HAS_WIFI
static Settings settings;                 // everything the Wi-Fi boards save, except the time format
static SaveTimer saves;                   // when a change is written, and the writes that failed

static void saveSettings();
#endif

bool readTimeFormat() {
  return EEPROM.read(EEPROM_TIME_FORMAT_ADDR) == 1;
}

void writeTimeFormat(bool is24Hour) {
  EEPROM.write(EEPROM_TIME_FORMAT_ADDR, is24Hour ? 1 : 0);
}

/** A blank EEPROM reads NO_DAY. */
void readEventDays(AlarmState* alarms, uint16_t* reminderDays) {
  #if HAS_WIFI
  for (uint8_t i = 0; i < MAX_ALARMS; i++) alarms[i].doneDay = settings.alarmDoneDays[i];
  for (uint8_t i = 0; i < MAX_REMINDERS; i++) reminderDays[i] = settings.reminderClearedDays[i];
  #else
  for (uint8_t i = 0; i != ALARM_COUNT; i++) {  // != : no warning when there are none
    EEPROM.get(EEPROM_ALARM_DONE_ADDR + 2 * i, alarms[i].doneDay);
  }
  for (uint8_t i = 0; i != REMINDER_COUNT; i++) {
    EEPROM.get(EEPROM_REMINDER_CLEARED_ADDR + 2 * i, reminderDays[i]);
  }
  #endif
}

void writeEventDays(const AlarmState* alarms, const uint16_t* reminderDays) {
  #if HAS_WIFI
  for (uint8_t i = 0; i < MAX_ALARMS; i++) settings.alarmDoneDays[i] = alarms[i].doneDay;
  for (uint8_t i = 0; i < MAX_REMINDERS; i++) settings.reminderClearedDays[i] = reminderDays[i];
  saveSettings();
  #else
  for (uint8_t i = 0; i != ALARM_COUNT; i++) {
    EEPROM.put(EEPROM_ALARM_DONE_ADDR + 2 * i, alarms[i].doneDay);
  }
  for (uint8_t i = 0; i != REMINDER_COUNT; i++) {
    EEPROM.put(EEPROM_REMINDER_CLEARED_ADDR + 2 * i, reminderDays[i]);
  }
  storageCommit();
  #endif
}

#if USE_SUN
void readPosition(Position* position) {
  #if HAS_WIFI
  *position = { settings.latitude, settings.longitude };
  #else
  EEPROM.get(EEPROM_POSITION_ADDR, *position);
  #endif
}

void writePosition(const Position& position) {
  #if HAS_WIFI
  settings.latitude = position.latitude;
  settings.longitude = position.longitude;
  clockSaveLater();
  #else
  EEPROM.put(EEPROM_POSITION_ADDR, position);
  storageCommit();
  #endif
}
#endif

#if HAS_WIFI
Settings* storageSettings() {
  return &settings;
}

/**
 * Reads the settings struct. Blank bytes give the defaults, and an older, shorter struct
 * keeps its fields. The defaults of the web UI settings are the config.h values.
 */
void loadSettings() {
  Settings defaults;
  settingsDefaults(&defaults);
  strlcpy(defaults.zoneRule, TIME_ZONE, ZONE_RULE_SIZE);
  defaults.dayBrightness = LED_BRIGHTNESS_HIGH;
  defaults.nightBrightness = LED_BRIGHTNESS_LOW;
  defaults.brightnessMode = BRIGHTNESS_MODE;
  defaults.nightStartHour = NIGHT_START_HOUR;
  defaults.nightEndHour = NIGHT_END_HOUR;
  defaults.hourlyChime = ENABLE_HOURLY_CHIME;
  defaults.powerSaving = ENABLE_POWER_SAVING;
  defaults.infoEverySeconds = DATE_DISPLAY_INTERVAL_MS / 1000;
  fontSafeText(defaults.welcomeText, WELCOME_TEXT_SIZE, WELCOME_MESSAGE);
  defaults.alarmCount = ALARM_COUNT;
  for (uint8_t i = 0; i < ALARM_COUNT; i++) defaults.alarms[i] = ALARMS[i];
  defaults.reminderCount = REMINDER_COUNT;
  for (uint8_t i = 0; i < REMINDER_COUNT; i++) copyFromFlash(&defaults.reminders[i], &REMINDERS[i], sizeof(Reminder));

  uint8_t bytes[STORAGE_SIZE - EEPROM_SETTINGS_ADDR];
  for (size_t i = 0; i < sizeof(bytes); i++) bytes[i] = EEPROM.read(EEPROM_SETTINGS_ADDR + i);
  settingsFromBytes(bytes, sizeof(bytes), defaults, &settings);
}

/**
 * Writes the settings. EEPROM.write() marks a byte as changed only when it differs,
 * and the commit writes the flash only when one did. (EEPROM.put() on the ESP32 marks
 * every byte as changed.)
 */
static void saveSettings() {
  settingsStamp(&settings);
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&settings);
  for (size_t i = 0; i < sizeof(Settings); i++) EEPROM.write(EEPROM_SETTINGS_ADDR + i, bytes[i]);
  // A failed commit keeps the bytes marked as changed, so the next try writes them again
  saves.saved(storageCommit(), millis());
}

void clockSaveLater() {
  saves.changed(millis());
}

void clockSaveFromHa() {
  saves.changedByHa(millis());
}

void saveSettingsWhenDue(uint32_t nowMs) {
  if (saves.due(nowMs)) saveSettings();
}

void clockSaveSettingsNow() {
  if (saves.waiting()) saveSettings();
}

void storageSaveView(SystemView* view) {
  view->saveFailing = saves.failing();
  view->saveFailures = saves.failures();
}

void clockSetWebPin(uint32_t pin) {
  settings.webPin = pin;
}

void clockSetWifiLogin(const char* name, const char* password) {
  // Cleared first, so no byte of an older, longer one stays behind
  memset(settings.wifiName, 0, WIFI_NAME_SIZE);
  memset(settings.wifiPassword, 0, WIFI_PASSWORD_SIZE);
  strlcpy(settings.wifiName, name, WIFI_NAME_SIZE);
  strlcpy(settings.wifiPassword, password, WIFI_PASSWORD_SIZE);
}

void clockSetPins(const int8_t* pins) {
  memcpy(settings.pins, pins, sizeof(settings.pins));
}

uint8_t alarmCount() { return settings.alarmCount; }
uint8_t reminderCount() { return settings.reminderCount; }
uint8_t dayBrightness() { return settings.dayBrightness; }
uint8_t nightBrightness() { return settings.nightBrightness; }
uint8_t brightnessMode() { return settings.brightnessMode; }
uint8_t nightStartHour() { return settings.nightStartHour; }
uint8_t nightEndHour() { return settings.nightEndHour; }
uint32_t infoEveryMs() { return settings.infoEverySeconds * 1000UL; }
#else
/**
 * Each start adds 1 to a counter in EEPROM. setup() sets it back to 0 after the welcome
 * message, so only starts where the power was cut before that count.
 */
bool countShortStart() {
  uint32_t cycleCount = 0;
  EEPROM.get(EEPROM_POWER_CYCLE_ADDR, cycleCount);
  cycleCount = nextBootCount(cycleCount, POWER_CYCLE_THRESHOLD);  // a blank EEPROM counts as 0

  if (cycleCount > POWER_CYCLE_THRESHOLD) {
    // Reset first, so a power cut while the new format scrolls does not switch it back
    EEPROM.put(EEPROM_POWER_CYCLE_ADDR, (uint32_t)0);
    storageCommit();
    return true;
  }
  EEPROM.put(EEPROM_POWER_CYCLE_ADDR, cycleCount);
  storageCommit();
  return false;
}

void startNotCutShort() {
  EEPROM.put(EEPROM_POWER_CYCLE_ADDR, (uint32_t)0);
  storageCommit();
}
#endif
