/**
 * @file Settings.h
 * @brief The settings of the Wi-Fi boards, kept in EEPROM from address 16 (tested on the PC)
 *
 * One struct holds everything the Wi-Fi boards save, except the 12/24 hour byte at
 * address 0. It starts with a magic number and its size. New fields only ever go at
 * the end, and each version ends on a 4 byte boundary with spare bytes, so the size
 * has no padding the compiler adds by itself. On load the stored bytes are copied
 * over the defaults: an older, shorter copy keeps its fields and the new fields keep
 * their defaults.
 *
 * The Nano does not use this. It keeps its fixed addresses (see src/Storage.cpp).
 *
 * @license MIT
 */

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stddef.h>
#include <stdint.h>

#include "ClockLimits.h"
#include "PinRules.h"
#include "Reminders.h"

const uint16_t SETTINGS_MAGIC = 0x4743;  // "GC", GPS clock
const uint8_t SETTINGS_MAX_ALARMS = 8;
const uint8_t SETTINGS_MAX_REMINDERS = 8;
const size_t WIFI_NAME_SIZE = 33;      // 32 bytes and the end mark
const size_t WIFI_PASSWORD_SIZE = 65;  // 63 characters or 64 hex digits, and the end mark
const size_t ZONE_NAME_SIZE = 32;      // "America/Argentina/Rio_Gallegos" is 30, and the end mark
const size_t ZONE_RULE_SIZE = 48;      // the longest rule in posix_tz_db is 44, and the end mark
const size_t WELCOME_TEXT_SIZE = 33;   // 32 characters and the end mark
const size_t HA_HOST_SIZE = 64;        // a broker name of 63 characters, and the end mark
const size_t HA_LOGIN_SIZE = 64;       // the MQTT user or password: 63 characters and the end mark
const uint16_t HA_DEFAULT_PORT = 1883;
const uint32_t NO_PIN = 0xFFFFFFFF;    // Settings::webPin before the first PIN is made
const uint16_t INFO_EVERY_MIN_SECONDS = 30;
const uint16_t INFO_EVERY_MAX_SECONDS = 3600;

// What a settings form changed (applySettingsForm() and applyHaForm() in WebForm.h),
// so the clock applies only that
const uint16_t CHANGED_ZONE = 0x01;
const uint16_t CHANGED_FORMAT = 0x02;      // 12/24 hour, kept at EEPROM address 0
const uint16_t CHANGED_BRIGHTNESS = 0x04;  // the brightness, its mode or the night hours
const uint16_t CHANGED_CHIME = 0x08;       // the chime, or the night hours it is quiet in
const uint16_t CHANGED_INFO = 0x10;
const uint16_t CHANGED_WELCOME = 0x20;
const uint16_t CHANGED_POWER = 0x40;
const uint16_t CHANGED_POSITION = 0x80;
const uint16_t CHANGED_HA = 0x100;         // Home Assistant: on or off, the broker or its login
const uint16_t CHANGED_CPU = 0x200;        // the CPU speed

struct Settings {
  uint16_t magic;  // SETTINGS_MAGIC. Anything else, for example a blank EEPROM, means no settings
  uint16_t size;   // sizeof(Settings) of the firmware that saved it

  // Version 1
  float latitude;   // the saved GPS position, NAN until the first fix
  float longitude;
  uint16_t alarmDoneDays[SETTINGS_MAX_ALARMS];           // the local day each alarm was last stopped
  uint16_t reminderClearedDays[SETTINGS_MAX_REMINDERS];  // the local day each reminder was last cleared
  char wifiName[WIFI_NAME_SIZE];                         // empty: no Wi-Fi set up yet
  char wifiPassword[WIFI_PASSWORD_SIZE];                 // empty: an open network
  uint8_t spare1[2];                                     // keeps the size a multiple of 4

  // Version 2: the web UI
  char zoneName[ZONE_NAME_SIZE];   // "Asia/Kolkata". Empty: the zone came from config.h and has no name
  char zoneRule[ZONE_RULE_SIZE];   // the POSIX rule of the zone, "IST-5:30"
  uint32_t webPin;                 // 0 to 999999, NO_PIN until the first one is made
  uint8_t dayBrightness;           // 0 to BRIGHTNESS_MAX
  uint8_t nightBrightness;         // 0 to BRIGHTNESS_MAX
  uint8_t brightnessMode;          // BRIGHTNESS_HOURS, BRIGHTNESS_SUN or BRIGHTNESS_LDR (ClockLimits.h)
  uint8_t nightStartHour;          // night brightness and a quiet chime from this hour...
  uint8_t nightEndHour;            // ...until just before this one
  uint8_t hourlyChime;             // 1: on
  uint8_t powerSaving;             // 1: on
  uint8_t cpuMhz;                  // the CPU speed: 0 for the board's own, else 80, 160 or 240
  uint16_t infoEverySeconds;       // the info scroll comes this often
  char welcomeText[WELCOME_TEXT_SIZE];  // scrolls once at start
  uint8_t spare3[1];               // keeps the size a multiple of 4

  // Version 3: alarms and reminders set in the web UI. config.h gives the first lists.
  uint8_t alarmCount;                            // 0 to SETTINGS_MAX_ALARMS
  uint8_t reminderCount;                         // 0 to SETTINGS_MAX_REMINDERS
  AlarmSetting alarms[SETTINGS_MAX_ALARMS];      // days with ALARM_OFF: switched off
  Reminder reminders[SETTINGS_MAX_REMINDERS];
  uint8_t spare4[2];                             // keeps the size a multiple of 4

  // Version 4: the pins set on the Hardware screen, in PinRole order (PinRules.h).
  // PIN_DEFAULT: the board's own pin.
  int8_t pins[PIN_ROLES];
  uint8_t spare5[1];  // keeps the size a multiple of 4

  // Version 5: Home Assistant over MQTT
  uint8_t haOn;                          // 1: on. Power saving stays off while it is on.
  uint8_t spare6;
  uint16_t haPort;                       // the broker's port, 1883 by default
  char haHost[HA_HOST_SIZE];             // the broker: a name or an IPv4 address
  char haUser[HA_LOGIN_SIZE];            // empty: no login
  char haPassword[HA_LOGIN_SIZE];        // never sent to the page or the serial monitor

  // New fields go here, at the end
};

static_assert(sizeof(AlarmSetting) == 3 && sizeof(Reminder) == 42, "Settings: the alarm and reminder layout is saved");
static_assert(sizeof(Settings) == 840, "Settings: version 5 is 840 bytes; add new fields at the end only");

/**
 * @brief The settings of a board that has saved nothing yet, without the values that
 * come from config.h: the zone rule, the welcome text, the alarms and the reminders are
 * empty. src/Storage.cpp fills them.
 */
void settingsDefaults(Settings* settings);

/**
 * @brief Reads settings from their stored bytes
 * @param bytes what EEPROM holds from address 16
 * @param length how many bytes there are
 * @param defaults the values for the fields an older copy does not have, and for a value
 * out of its range
 * @return false when there are no settings (wrong magic number or size): then they are the defaults
 */
bool settingsFromBytes(const uint8_t* bytes, size_t length, const Settings& defaults, Settings* settings);

/** @brief Sets the magic number and the size, before a save */
void settingsStamp(Settings* settings);

/**
 * @brief A new alarm list from the web UI or Home Assistant
 *
 * Each alarm that stays keeps its live state and its saved done day (see
 * carryAlarmStates()). A new or changed alarm starts fresh. The two are carried apart,
 * because a stop under a test time is live only and never saved.
 * @param liveStates the event code's states, SETTINGS_MAX_ALARMS of them
 */
void settingsSetAlarms(Settings* settings, AlarmState* liveStates, const AlarmSetting* list, uint8_t count);

/**
 * @brief A new reminder list from the web UI, as settingsSetAlarms()
 * @param liveClearedDays the event code's cleared days, SETTINGS_MAX_REMINDERS of them
 */
void settingsSetReminders(Settings* settings, uint16_t* liveClearedDays, const Reminder* list, uint8_t count);

/** @brief The alarms for the event code: one switched off gets no days, so it is never due */
void settingsActiveAlarms(const Settings& settings, AlarmSetting out[SETTINGS_MAX_ALARMS]);

/**
 * @brief true for a network name of 1 to 32 bytes, and a password that is empty
 * (an open network), 8 to 63 characters, or 64 hex digits
 */
bool validWifiLogin(const char* name, const char* password);

/**
 * @brief A latitude or longitude kept to 2 decimals, about 1 km: enough for the sun
 * times, which move by less than 4 s, and no closer home position on the network.
 * NAN stays NAN.
 */
float roundedPosition(float degrees);

/** @brief The CPU speeds of a board, in MHz: its own speed at start, and the fastest it offers */
struct CpuSpeeds {
  uint8_t own;
  uint8_t top;
};

/** @brief A CPU speed the board takes: 0 for its own, or 80, 160 or 240 up to its top */
bool cpuSpeedAllowed(const CpuSpeeds& speeds, uint8_t mhz);

/** @brief The speed to run at: 80 MHz with power saving, else the saved one, or the board's own */
uint8_t cpuSpeedToRun(const CpuSpeeds& speeds, uint8_t saved, bool powerSaving);

/** @brief "hours", "sun" or "ldr": a brightness mode in the web forms and replies. "sun" for a bad number. */
const char* brightnessModeKey(uint8_t mode);

/** @brief The brightness mode of a key, or BRIGHTNESS_MODES for an unknown key */
uint8_t brightnessModeFromKey(const char* key);

/** @brief "once", "monthly", "yearly", or "days" for a day set: a reminder repeat in the web forms and replies */
const char* reminderRepeatKey(uint8_t repeat);

/**
 * @brief The repeat of a key: ONCE, MONTHLY or YEARLY, or 0 for "days", a day set that
 * comes in its own field
 * @return false for an unknown key
 */
bool reminderRepeatFromKey(const char* key, uint8_t* repeat);

/** The text for a login validWifiLogin() refuses. The setup page and the web UI show it. */
#define WIFI_LOGIN_ERROR \
  "The network name needs 1 to 32 characters. The password needs 8 to 63 characters, " \
  "or 64 hex digits, or none for an open network."

#endif // SETTINGS_H
