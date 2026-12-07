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
  settingsStamp(settings);
}

void settingsStamp(Settings* settings) {
  settings->magic = SETTINGS_MAGIC;
  settings->size = sizeof(Settings);
}

bool settingsFromBytes(const uint8_t* bytes, size_t length, Settings* settings) {
  settingsDefaults(settings);
  if (length < 4) return false;
  uint16_t magic, size;
  memcpy(&magic, bytes, 2);
  memcpy(&size, bytes + 2, 2);
  if (magic != SETTINGS_MAGIC || size < 4 || size > length) return false;

  // An older copy is shorter: its fields are copied and the rest keep the defaults.
  // A newer one (after going back to older firmware) is longer: the fields this
  // firmware knows are copied, so going back loses nothing it uses.
  memcpy(settings, bytes, size < sizeof(Settings) ? size : sizeof(Settings));
  settingsStamp(settings);
  settings->wifiName[WIFI_NAME_SIZE - 1] = '\0';
  settings->wifiPassword[WIFI_PASSWORD_SIZE - 1] = '\0';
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
