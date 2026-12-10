/**
 * @file Settings.cpp
 * @brief The settings of the Wi-Fi boards (see Settings.h)
 *
 * @license MIT
 */

#include "Settings.h"

#include <math.h>
#include <string.h>

#include "Events.h"

void settingsDefaults(Settings* settings) {
  memset(settings, 0, sizeof(Settings));
  settings->latitude = NAN;
  settings->longitude = NAN;
  for (uint8_t i = 0; i < SETTINGS_MAX_ALARMS; i++) settings->alarmDoneDays[i] = NO_DAY;
  for (uint8_t i = 0; i < SETTINGS_MAX_REMINDERS; i++) settings->reminderClearedDays[i] = NO_DAY;
  settings->webPin = NO_PIN;
  settings->dayBrightness = 10;
  settings->nightBrightness = 5;
  settings->brightnessMode = BRIGHTNESS_SUN;
  settings->nightStartHour = 21;
  settings->nightEndHour = 7;
  settings->infoEverySeconds = 150;
  for (int8_t& pin : settings->pins) pin = PIN_DEFAULT;
  settings->haPort = HA_DEFAULT_PORT;
  settingsStamp(settings);
}

void settingsStamp(Settings* settings) {
  settings->magic = SETTINGS_MAGIC;
  settings->size = sizeof(Settings);
}

static_assert(SETTINGS_MAX_ALARMS <= 16 && SETTINGS_MAX_REMINDERS <= 16, "carryValues() takes at most 16 old items");

void settingsSetAlarms(Settings* settings, AlarmState* liveStates, const AlarmSetting* list, uint8_t count) {
  AlarmState live[SETTINGS_MAX_ALARMS], saved[SETTINGS_MAX_ALARMS], savedNew[SETTINGS_MAX_ALARMS];
  for (uint8_t i = 0; i < SETTINGS_MAX_ALARMS; i++) saved[i].doneDay = settings->alarmDoneDays[i];
  carryAlarmStates(settings->alarms, liveStates, settings->alarmCount, list, live, count);
  carryAlarmStates(settings->alarms, saved, settings->alarmCount, list, savedNew, count);
  for (uint8_t i = 0; i < SETTINGS_MAX_ALARMS; i++) {
    liveStates[i] = i < count ? live[i] : AlarmState();
    settings->alarmDoneDays[i] = i < count ? savedNew[i].doneDay : NO_DAY;
    settings->alarms[i] = i < count ? list[i] : AlarmSetting();
  }
  settings->alarmCount = count;
}

void settingsSetReminders(Settings* settings, uint16_t* liveClearedDays, const Reminder* list, uint8_t count) {
  uint16_t live[SETTINGS_MAX_REMINDERS], saved[SETTINGS_MAX_REMINDERS];
  carryClearedDays(settings->reminders, liveClearedDays, settings->reminderCount, list, live, count);
  carryClearedDays(settings->reminders, settings->reminderClearedDays, settings->reminderCount, list, saved, count);
  for (uint8_t i = 0; i < SETTINGS_MAX_REMINDERS; i++) {
    liveClearedDays[i] = i < count ? live[i] : NO_DAY;
    settings->reminderClearedDays[i] = i < count ? saved[i] : NO_DAY;
    settings->reminders[i] = i < count ? list[i] : Reminder();
  }
  settings->reminderCount = count;
}

void settingsActiveAlarms(const Settings& settings, AlarmSetting out[SETTINGS_MAX_ALARMS]) {
  for (uint8_t i = 0; i < SETTINGS_MAX_ALARMS; i++) {
    out[i] = settings.alarms[i];
    if (out[i].days & ALARM_OFF) out[i].days = 0;  // switched off: never due
  }
}

/** A value out of its range, for example from flash that went bad, takes the default. */
static void keepInRange(Settings* settings, const Settings& defaults) {
  if (settings->webPin > 999999UL) settings->webPin = NO_PIN;
  if (settings->dayBrightness > BRIGHTNESS_MAX) settings->dayBrightness = defaults.dayBrightness;
  if (settings->nightBrightness > BRIGHTNESS_MAX) settings->nightBrightness = defaults.nightBrightness;
  if (settings->brightnessMode >= BRIGHTNESS_MODES) settings->brightnessMode = defaults.brightnessMode;
  if (settings->nightStartHour > LAST_HOUR) settings->nightStartHour = defaults.nightStartHour;
  if (settings->nightEndHour > LAST_HOUR) settings->nightEndHour = defaults.nightEndHour;
  if (settings->hourlyChime > 1) settings->hourlyChime = defaults.hourlyChime;
  if (settings->powerSaving > 1) settings->powerSaving = defaults.powerSaving;
  // Whether this board can run it is checked when it runs (cpuSpeedToRun()), which knows the board
  if (!cpuSpeedAllowed({ 240, 240 }, settings->cpuMhz)) settings->cpuMhz = 0;
  if (settings->infoEverySeconds < INFO_EVERY_MIN_SECONDS || settings->infoEverySeconds > INFO_EVERY_MAX_SECONDS) {
    settings->infoEverySeconds = defaults.infoEverySeconds;
  }
  settings->wifiName[WIFI_NAME_SIZE - 1] = '\0';
  settings->wifiPassword[WIFI_PASSWORD_SIZE - 1] = '\0';
  settings->zoneName[ZONE_NAME_SIZE - 1] = '\0';
  settings->zoneRule[ZONE_RULE_SIZE - 1] = '\0';
  settings->welcomeText[WELCOME_TEXT_SIZE - 1] = '\0';
  bool alarmsOk = settings->alarmCount <= SETTINGS_MAX_ALARMS;
  for (uint8_t i = 0; alarmsOk && i < settings->alarmCount; i++) alarmsOk = validAlarm(settings->alarms[i]);
  if (!alarmsOk) {
    settings->alarmCount = defaults.alarmCount;
    memcpy(settings->alarms, defaults.alarms, sizeof(settings->alarms));
  }
  bool remindersOk = settings->reminderCount <= SETTINGS_MAX_REMINDERS;
  for (uint8_t i = 0; remindersOk && i < settings->reminderCount; i++) {
    remindersOk = validReminder(settings->reminders[i]);
  }
  if (!remindersOk) {
    settings->reminderCount = defaults.reminderCount;
    memcpy(settings->reminders, defaults.reminders, sizeof(settings->reminders));
  }
  for (Reminder& reminder : settings->reminders) {
    reminder.text[REMINDER_TEXT_SIZE - 1] = '\0';
    keepFontCharacters(reminder.text);
  }
  // Whether a pin suits the board is checked at start (pinsInUse()), which knows the chip
  for (int8_t& pin : settings->pins) {
    if (pin < PIN_DEFAULT || pin > 63) pin = PIN_DEFAULT;
  }
  if (settings->zoneRule[0] == '\0') {
    memcpy(settings->zoneName, defaults.zoneName, ZONE_NAME_SIZE);
    memcpy(settings->zoneRule, defaults.zoneRule, ZONE_RULE_SIZE);
  }
  if (settings->haPort == 0) settings->haPort = defaults.haPort;
  settings->haHost[HA_HOST_SIZE - 1] = '\0';
  settings->haUser[HA_LOGIN_SIZE - 1] = '\0';
  settings->haPassword[HA_LOGIN_SIZE - 1] = '\0';
  if (settings->haOn > 1 || settings->haHost[0] == '\0') settings->haOn = 0;
  if (settings->haOn) settings->powerSaving = 0;
}

bool settingsFromBytes(const uint8_t* bytes, size_t length, const Settings& defaults, Settings* settings) {
  *settings = defaults;
  settingsStamp(settings);
  if (length < 4) return false;
  uint16_t magic, size;
  memcpy(&magic, bytes, 2);
  memcpy(&size, bytes + 2, 2);
  if (magic != SETTINGS_MAGIC || size < 4 || size > length) return false;

  // An older copy is shorter: its fields are copied and the rest keep the defaults.
  // A newer one (after going back to older firmware) is longer: the fields this
  // firmware knows are copied, when it fits in this firmware's storage. Firmware before
  // version 3 reads only 496 bytes, so going back to it resets the settings.
  memcpy(settings, bytes, size < sizeof(Settings) ? size : sizeof(Settings));
  settingsStamp(settings);
  keepInRange(settings, defaults);
  return true;
}

static bool isHexDigit(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool validWifiLogin(const char* name, const char* password) {
  size_t nameLength = strlen(name);
  if (nameLength < 1 || nameLength > WIFI_NAME_SIZE - 1) return false;
  size_t length = strlen(password);
  if (length == 0) return true;
  if (length >= 8 && length <= 63) return true;
  if (length != 64) return false;
  for (size_t i = 0; i < length; i++) {
    if (!isHexDigit(password[i])) return false;
  }
  return true;
}

// The keys the web forms and replies use, in mode order and in repeat order
static const char* const BRIGHTNESS_MODE_KEYS[BRIGHTNESS_MODES] = { "hours", "sun", "ldr" };
static const char* const REPEAT_KEYS[] = { "once", "monthly", "yearly", "days" };  // ONCE, MONTHLY, YEARLY, a day set
static const uint8_t REPEAT_KEY_COUNT = sizeof(REPEAT_KEYS) / sizeof(REPEAT_KEYS[0]);
static const uint8_t DAYS_KEY = REPEAT_KEY_COUNT - 1;
static_assert(MONTHLY == ONCE + 1 && YEARLY == ONCE + 2 && DAYS_KEY == 3, "REPEAT_KEYS: ONCE to YEARLY, then days");

const char* brightnessModeKey(uint8_t mode) {
  return BRIGHTNESS_MODE_KEYS[mode < BRIGHTNESS_MODES ? mode : BRIGHTNESS_SUN];
}

uint8_t brightnessModeFromKey(const char* key) {
  uint8_t mode = 0;
  while (mode < BRIGHTNESS_MODES && strcmp(key, BRIGHTNESS_MODE_KEYS[mode]) != 0) mode++;
  return mode;
}

const char* reminderRepeatKey(uint8_t repeat) {
  return REPEAT_KEYS[repeat >= ONCE && repeat <= YEARLY ? repeat - ONCE : DAYS_KEY];
}

bool reminderRepeatFromKey(const char* key, uint8_t* repeat) {
  for (uint8_t i = 0; i < REPEAT_KEY_COUNT; i++) {
    if (strcmp(key, REPEAT_KEYS[i]) == 0) {
      *repeat = i < DAYS_KEY ? (uint8_t)(ONCE + i) : 0;
      return true;
    }
  }
  return false;
}

float roundedPosition(float degrees) { return roundf(degrees * 100.0f) / 100.0f; }

bool cpuSpeedAllowed(const CpuSpeeds& speeds, uint8_t mhz) {
  if (mhz == 0) return true;
  return (mhz == 80 || mhz == 160 || mhz == 240) && mhz <= speeds.top;
}

uint8_t cpuSpeedToRun(const CpuSpeeds& speeds, uint8_t saved, bool powerSaving) {
  if (powerSaving) return 80;
  return saved != 0 && cpuSpeedAllowed(speeds, saved) ? saved : speeds.own;
}
