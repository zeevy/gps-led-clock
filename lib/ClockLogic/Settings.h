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
 * The Nano does not use this. It keeps its fixed addresses (see main.cpp).
 *
 * @license MIT
 */

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stddef.h>
#include <stdint.h>

const uint16_t SETTINGS_MAGIC = 0x4743;  // "GC", GPS clock
const uint8_t SETTINGS_MAX_ALARMS = 8;
const uint8_t SETTINGS_MAX_REMINDERS = 8;
const size_t WIFI_NAME_SIZE = 33;      // 32 bytes and the end mark
const size_t WIFI_PASSWORD_SIZE = 65;  // 63 characters or 64 hex digits, and the end mark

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

  // New fields go here, at the end
};

static_assert(sizeof(Settings) == 144, "Settings: version 1 is 144 bytes; add new fields at the end only");

/** @brief The settings of a board that has saved nothing yet */
void settingsDefaults(Settings* settings);

/**
 * @brief Reads settings from their stored bytes
 * @param bytes what EEPROM holds from address 16
 * @param length how many bytes there are
 * @return false when there are no settings (wrong magic number or size): then they are the defaults
 */
bool settingsFromBytes(const uint8_t* bytes, size_t length, Settings* settings);

/** @brief Sets the magic number and the size, before a save */
void settingsStamp(Settings* settings);

/**
 * @brief true for a network name of 1 to 32 bytes, and a password that is empty
 * (an open network), 8 to 63 characters, or 64 hex digits
 */
bool validWifiLogin(const char* name, const char* password);

#endif // SETTINGS_H
