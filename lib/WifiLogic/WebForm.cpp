/**
 * @file WebForm.cpp
 * @brief Reads the forms of the web UI (see WebForm.h)
 *
 * @license MIT
 */

#include "WebForm.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ClockLogic.h"
#include "Message.h"
#include "Sun.h"

// The error texts below quote these limits. A change here needs the texts changed too.
static_assert(BRIGHTNESS_MAX == 15 && LAST_HOUR == 23 && LAST_MINUTE == 59 && COUNTDOWN_MAX_DAYS == 255,
              "the error texts quote these limits");
static_assert(INFO_EVERY_MIN_SECONDS == 30 && INFO_EVERY_MAX_SECONDS == 3600 && WELCOME_TEXT_SIZE == 33 &&
                  REMINDER_TEXT_SIZE == 33 && HA_HOST_SIZE == 64 && HA_LOGIN_SIZE == 64,
              "the error texts quote these limits");

const char* formValue(const FormField* fields, uint8_t count, const char* name) {
  for (uint8_t i = 0; i < count; i++) {
    if (strcmp(fields[i].name, name) == 0) return fields[i].value;
  }
  return nullptr;
}

const char* formValue(const FormField* fields, uint8_t count, FlashText name) {
  for (uint8_t i = 0; i < count; i++) {
    if (sameText(fields[i].name, name)) return fields[i].value;
  }
  return nullptr;
}

// ----------------------------------------------------------------------------
// Settings
// ----------------------------------------------------------------------------

/** Digits only, at most max. */
static bool readNumber(const char* text, uint32_t max, uint32_t* out) {
  if (!text || !*text || strlen(text) > 10) return false;
  uint64_t value = 0;
  for (const char* p = text; *p; p++) {
    if (*p < '0' || *p > '9') return false;
    value = value * 10 + (uint64_t)(*p - '0');
  }
  if (value > max) return false;
  *out = (uint32_t)value;
  return true;
}

/** "1" or "0". */
static bool readSwitch(const char* text, bool* out) {
  if (!text || (strcmp(text, "1") != 0 && strcmp(text, "0") != 0)) return false;
  *out = text[0] == '1';
  return true;
}

static bool readFloat(const char* text, float* out) {
  if (!text || !*text) return false;
  char* end = nullptr;
  double value = strtod(text, &end);
  if (*end != '\0' || isnan(value) || isinf(value)) return false;
  *out = (float)value;
  return true;
}

static bool zoneNameChar(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
         c == '/' || c == '_' || c == '+' || c == '-';
}

static bool validZone(const char* name, const char* rule) {
  size_t nameLength = strlen(name);
  size_t ruleLength = strlen(rule);
  if (nameLength < 1 || nameLength > ZONE_NAME_SIZE - 1) return false;
  if (ruleLength < 1 || ruleLength > ZONE_RULE_SIZE - 1) return false;
  for (const char* p = name; *p; p++) {
    if (!zoneNameChar(*p)) return false;
  }
  for (const char* p = rule; *p; p++) {
    if (*p < 0x21 || *p > 0x7E) return false;
  }
  return true;
}

/** Marks bit in changed when the value differs from before. */
static void note(uint16_t* changed, uint16_t bit, bool differs) {
  if (differs) *changed |= bit;
}

bool applySettingsForm(const FormField* fields, uint8_t count, Settings* settings, const CpuSpeeds& speeds,
                       bool* is24Hour, uint16_t* changed, FlashText* error) {
  Settings next = *settings;
  bool format24 = *is24Hour;
  uint16_t bits = 0;
  const char* value;
  uint32_t number;
  bool on;

  const char* zone = formValue(fields, count, F("zone"));
  const char* rule = formValue(fields, count, F("rule"));
  if (zone || rule) {
    if (!zone || !rule) {
      *error = F("Send the zone and its rule together.");
      return false;
    }
    if (!validZone(zone, rule)) {
      *error = F("Pick a time zone from the list.");
      return false;
    }
    note(&bits, CHANGED_ZONE, strcmp(zone, next.zoneName) != 0 || strcmp(rule, next.zoneRule) != 0);
    memset(next.zoneName, 0, ZONE_NAME_SIZE);
    memset(next.zoneRule, 0, ZONE_RULE_SIZE);
    strcpy(next.zoneName, zone);
    strcpy(next.zoneRule, rule);
  }

  if ((value = formValue(fields, count, F("h24")))) {
    if (!readSwitch(value, &on)) {
      *error = F("The time format is 1 for 24 hour or 0 for 12 hour.");
      return false;
    }
    note(&bits, CHANGED_FORMAT, on != format24);
    format24 = on;
  }

  const FlashText BRIGHTNESS_FIELDS[] = { F("dayBri"), F("nightBri") };
  uint8_t* brightness[] = { &next.dayBrightness, &next.nightBrightness };
  for (uint8_t i = 0; i < 2; i++) {
    if ((value = formValue(fields, count, BRIGHTNESS_FIELDS[i]))) {
      if (!readNumber(value, BRIGHTNESS_MAX, &number)) {
        *error = F("The brightness is 0 to 15.");
        return false;
      }
      note(&bits, CHANGED_BRIGHTNESS, number != *brightness[i]);
      *brightness[i] = (uint8_t)number;
    }
  }

  if ((value = formValue(fields, count, F("briMode")))) {
    uint8_t mode = brightnessModeFromKey(value);
    if (mode == BRIGHTNESS_MODES) {
      *error = F("The brightness mode is sun, hours or ldr.");
      return false;
    }
    note(&bits, CHANGED_BRIGHTNESS, mode != next.brightnessMode);
    next.brightnessMode = mode;
  }

  const FlashText HOUR_FIELDS[] = { F("nightFrom"), F("nightTo") };
  uint8_t* hours[] = { &next.nightStartHour, &next.nightEndHour };
  for (uint8_t i = 0; i < 2; i++) {
    if ((value = formValue(fields, count, HOUR_FIELDS[i]))) {
      if (!readNumber(value, LAST_HOUR, &number)) {
        *error = F("The night hours are 0 to 23.");
        return false;
      }
      note(&bits, CHANGED_BRIGHTNESS | CHANGED_CHIME, number != *hours[i]);
      *hours[i] = (uint8_t)number;
    }
  }

  if ((value = formValue(fields, count, F("chime")))) {
    if (!readSwitch(value, &on)) {
      *error = F("The chime is 1 for on or 0 for off.");
      return false;
    }
    note(&bits, CHANGED_CHIME, on != (next.hourlyChime != 0));
    next.hourlyChime = on ? 1 : 0;
  }

  if ((value = formValue(fields, count, F("infoEvery")))) {
    if (!readNumber(value, INFO_EVERY_MAX_SECONDS, &number) || number < INFO_EVERY_MIN_SECONDS) {
      *error = F("The info scroll comes every 30 to 3600 seconds.");
      return false;
    }
    note(&bits, CHANGED_INFO, number != next.infoEverySeconds);
    next.infoEverySeconds = (uint16_t)number;
  }

  if ((value = formValue(fields, count, F("welcome")))) {
    char text[WELCOME_TEXT_SIZE];
    if (fontSafeText(text, sizeof(text), value) > WELCOME_TEXT_SIZE - 1) {
      *error = F("The welcome text is at most 32 characters.");
      return false;
    }
    note(&bits, CHANGED_WELCOME, strcmp(text, next.welcomeText) != 0);
    memset(next.welcomeText, 0, WELCOME_TEXT_SIZE);
    strcpy(next.welcomeText, text);
  }

  if ((value = formValue(fields, count, F("saving")))) {
    if (!readSwitch(value, &on)) {
      *error = F("Power saving is 1 for on or 0 for off.");
      return false;
    }
    if (on && next.haOn) {
      *error = F("Power saving stays off while Home Assistant is on.");
      return false;
    }
    note(&bits, CHANGED_POWER, on != (next.powerSaving != 0));
    next.powerSaving = on ? 1 : 0;
  }

  if ((value = formValue(fields, count, F("cpu")))) {
    if (!readNumber(value, 255, &number) || !cpuSpeedAllowed(speeds, (uint8_t)number)) {
      *error = F("Pick a CPU speed from the list.");
      return false;
    }
    uint8_t mhz = number == speeds.own ? 0 : (uint8_t)number;  // the board's own stays 0
    note(&bits, CHANGED_CPU, mhz != next.cpuMhz);
    next.cpuMhz = mhz;
  }

  const char* lat = formValue(fields, count, F("lat"));
  const char* lon = formValue(fields, count, F("lon"));
  if (lat || lon) {
    if (!lat || !lon) {
      *error = F("Send the latitude and the longitude together.");
      return false;
    }
    float latitude = NAN;
    float longitude = NAN;
    bool clear = lat[0] == '\0' && lon[0] == '\0';
    if (!clear && (!readFloat(lat, &latitude) || !readFloat(lon, &longitude) || !validPosition(latitude, longitude))) {
      *error = F("The latitude is -90 to 90 and the longitude -180 to 180.");
      return false;
    }
    latitude = roundedPosition(latitude);
    longitude = roundedPosition(longitude);
    bool same = clear ? isnan(next.latitude) && isnan(next.longitude)
                      : latitude == next.latitude && longitude == next.longitude;
    note(&bits, CHANGED_POSITION, !same);
    next.latitude = latitude;
    next.longitude = longitude;
  }

  *settings = next;
  *is24Hour = format24;
  *changed = bits;
  return true;
}

// ----------------------------------------------------------------------------
// Wi-Fi and time
// ----------------------------------------------------------------------------

// A broker name or an IPv4 address: letters, digits, dots, dashes and underscores
static bool validHost(const char* host) {
  size_t length = strlen(host);
  if (length == 0 || length >= HA_HOST_SIZE) return false;
  for (const char* c = host; *c; c++) {
    bool letter = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z');
    if (!letter && !(*c >= '0' && *c <= '9') && *c != '.' && *c != '-' && *c != '_') return false;
  }
  return host[0] != '.' && host[0] != '-';
}

// Printable ASCII only, so the login is the same bytes whatever the phone keyboard sends
static bool validLogin(const char* text) {
  if (strlen(text) >= HA_LOGIN_SIZE) return false;
  for (const char* c = text; *c; c++) {
    if (*c < 0x20 || *c > 0x7E) return false;
  }
  return true;
}

bool applyHaForm(const FormField* fields, uint8_t count, Settings* settings, uint16_t* changed, FlashText* error) {
  Settings next = *settings;
  const char* value;
  uint32_t number;
  bool on;
  if ((value = formValue(fields, count, F("host")))) {
    if (!validHost(value)) {
      *error = F("The broker is a name or an IP address of up to 63 letters, digits, dots, dashes and underscores, not starting with a dot or a dash.");
      return false;
    }
    memset(next.haHost, 0, HA_HOST_SIZE);
    strcpy(next.haHost, value);
  }
  if ((value = formValue(fields, count, F("port")))) {
    if (!readNumber(value, 65535, &number) || number == 0) {
      *error = F("The port is 1 to 65535.");
      return false;
    }
    next.haPort = (uint16_t)number;
  }
  if ((value = formValue(fields, count, F("user")))) {
    if (!validLogin(value)) {
      *error = F("The user is up to 63 letters, digits and plain symbols.");
      return false;
    }
    memset(next.haUser, 0, HA_LOGIN_SIZE);
    strcpy(next.haUser, value);
  }
  if ((value = formValue(fields, count, F("password")))) {
    if (!validLogin(value)) {
      *error = F("The password is up to 63 letters, digits and plain symbols.");
      return false;
    }
    memset(next.haPassword, 0, HA_LOGIN_SIZE);
    strcpy(next.haPassword, value);
  }
  if ((value = formValue(fields, count, F("on")))) {
    if (!readSwitch(value, &on)) {
      *error = F("Home Assistant is 1 for on or 0 for off.");
      return false;
    }
    next.haOn = on ? 1 : 0;
  }
  if (next.haOn && next.haHost[0] == '\0') {
    *error = F("Set the broker first.");
    return false;
  }
  // A new broker gets the saved password only when it is typed again, so a changed
  // address cannot carry it off to another machine
  if (strcmp(next.haHost, settings->haHost) != 0 && settings->haPassword[0] != '\0' &&
      formValue(fields, count, F("password")) == nullptr) {
    *error = F("Type the password again for the new broker, or tick No password.");
    return false;
  }

  uint16_t bits = 0;
  note(&bits, CHANGED_HA,
       next.haOn != settings->haOn || next.haPort != settings->haPort || strcmp(next.haHost, settings->haHost) != 0 ||
           strcmp(next.haUser, settings->haUser) != 0 || strcmp(next.haPassword, settings->haPassword) != 0);
  if (next.haOn && next.powerSaving) {
    next.powerSaving = 0;
    bits |= CHANGED_POWER;
  }
  *settings = next;
  *changed = bits;
  return true;
}

bool wifiFormLogin(const char* ssid, const char* password, const Settings& saved, char* name, char* pass,
                   FlashText* error) {
  if (!ssid) ssid = "";
  if (!password) password = strcmp(ssid, saved.wifiName) == 0 ? saved.wifiPassword : "";
  if (!validWifiLogin(ssid, password)) {
    *error = F(WIFI_LOGIN_ERROR);
    return false;
  }
  memset(name, 0, WIFI_NAME_SIZE);
  memset(pass, 0, WIFI_PASSWORD_SIZE);
  strcpy(name, ssid);
  strcpy(pass, password);
  return true;
}

// ----------------------------------------------------------------------------
// Alarms, reminders and the message
// ----------------------------------------------------------------------------

/**
 * Splits "a,b,c" at the commas, into at most max parts. The last part keeps any
 * commas after it. Returns how many parts there are.
 */
static uint8_t splitAtCommas(char* text, char** parts, uint8_t max) {
  uint8_t found = 0;
  parts[found++] = text;
  for (char* p = text; *p && found < max; p++) {
    if (*p == ',') {
      *p = '\0';
      parts[found++] = p + 1;
    }
  }
  return found;
}

bool formVersionMatches(const FormField* fields, uint8_t count, uint32_t version) {
  const char* value = formValue(fields, count, F("v"));
  if (value == nullptr) return true;
  uint32_t number = 0;
  return readNumber(value, 0xFFFFFFFFUL, &number) && number == version;
}

/** The list size from the field n, at most max. */
static bool readListSize(const FormField* fields, uint8_t count, uint8_t max, uint8_t* size, FlashText* error,
                         FlashText tooMany) {
  uint32_t number = 0;
  if (!readNumber(formValue(fields, count, F("n")), 255, &number)) {
    *error = F("Send the list size as n.");
    return false;
  }
  if (number > max) {
    *error = tooMany;
    return false;
  }
  *size = (uint8_t)number;
  return true;
}

bool applyAlarmsForm(const FormField* fields, uint8_t count, AlarmSetting* alarms, uint8_t* alarmCount,
                     FlashText* error) {
  uint8_t size = 0;
  if (!readListSize(fields, count, SETTINGS_MAX_ALARMS, &size, error, F("Up to 8 alarms."))) return false;
  AlarmSetting next[SETTINGS_MAX_ALARMS];
  for (uint8_t i = 0; i < size; i++) {
    char name[4] = { 'a', (char)('0' + i), '\0', '\0' };
    const char* value = formValue(fields, count, name);
    char copy[24];
    char* parts[4];
    uint32_t hour, minute, days, on;
    if (!value || strlen(value) >= sizeof(copy)) {
      *error = F("Send each alarm as hour,minute,days,on.");
      return false;
    }
    strcpy(copy, value);
    if (splitAtCommas(copy, parts, 4) != 4 || !readNumber(parts[0], 255, &hour) ||
        !readNumber(parts[1], 255, &minute) || !readNumber(parts[2], 255, &days) || !readNumber(parts[3], 1, &on)) {
      *error = F("Send each alarm as hour,minute,days,on.");
      return false;
    }
    if (hour > LAST_HOUR || minute > LAST_MINUTE) {
      *error = F("An alarm time is 00:00 to 23:59.");
      return false;
    }
    if (days < 1 || days > EVERY_DAY) {
      *error = F("Pick at least one day for each alarm.");
      return false;
    }
    next[i].hour = (uint8_t)hour;
    next[i].minute = (uint8_t)minute;
    next[i].days = (uint8_t)(days | (on ? 0 : ALARM_OFF));
  }
  memcpy(alarms, next, sizeof(AlarmSetting) * size);
  *alarmCount = size;
  return true;
}

bool applyRemindersForm(const FormField* fields, uint8_t count, Reminder* reminders, uint8_t* reminderCount,
                        FlashText* error) {
  uint8_t size = 0;
  if (!readListSize(fields, count, SETTINGS_MAX_REMINDERS, &size, error, F("Up to 8 reminders."))) return false;
  const FlashText FORM = F("Send each reminder as repeat,days,year,day,month,hour,minute,countdown,text.");
  Reminder next[SETTINGS_MAX_REMINDERS];
  for (uint8_t i = 0; i < size; i++) {
    char name[4] = { 'r', (char)('0' + i), '\0', '\0' };
    const char* value = formValue(fields, count, name);
    char copy[160];  // the numbers and a text of up to 32 characters, some of them 3 bytes
    char* parts[9];
    if (!value || strlen(value) >= sizeof(copy)) {
      *error = FORM;
      return false;
    }
    strcpy(copy, value);
    uint32_t numbers[7];  // days, year, day, month, hour, minute, countdown
    static const uint32_t MAX[7] = { EVERY_DAY, LAST_YEAR, 31, 12, LAST_HOUR, LAST_MINUTE, COUNTDOWN_MAX_DAYS };
    bool ok = splitAtCommas(copy, parts, 9) == 9;
    for (uint8_t k = 0; ok && k < 7; k++) ok = readNumber(parts[k + 1], 0xFFFF, &numbers[k]);
    if (!ok) {
      *error = FORM;
      return false;
    }
    if (numbers[4] > MAX[4] || numbers[5] > MAX[5]) {
      *error = F("A reminder time is 00:00 to 23:59.");
      return false;
    }
    if (numbers[6] > MAX[6]) {
      *error = F("The countdown is 0 to 255 days.");
      return false;
    }
    Reminder& reminder = next[i];
    memset(&reminder, 0, sizeof(reminder));
    if (!reminderRepeatFromKey(parts[0], &reminder.repeat)) {
      *error = F("A reminder repeats once, days, monthly or yearly.");
      return false;
    }
    if (reminder.repeat == 0) {  // "days": the day set is the first number
      if (numbers[0] < 1 || numbers[0] > EVERY_DAY) {
        *error = F("Pick at least one day for each weekly reminder.");
        return false;
      }
      reminder.repeat = (uint8_t)numbers[0];
    } else if (reminder.repeat == ONCE) {
      reminder.year = (uint16_t)(numbers[1] <= MAX[1] ? numbers[1] : 0);
    }
    if (reminder.repeat >= ONCE) {
      reminder.day = (uint8_t)(numbers[2] <= MAX[2] ? numbers[2] : 0);
      if (reminder.repeat != MONTHLY) reminder.month = (uint8_t)(numbers[3] <= MAX[3] ? numbers[3] : 0);
    }
    reminder.hour = (uint8_t)numbers[4];
    reminder.minute = (uint8_t)numbers[5];
    reminder.countdownDays = (uint8_t)numbers[6];
    size_t length = fontSafeText(reminder.text, REMINDER_TEXT_SIZE, parts[8]);
    if (length == 0 || length > REMINDER_TEXT_SIZE - 1) {
      *error = F("Each reminder needs a text of 1 to 32 characters.");
      return false;
    }
    if (!validReminder(reminder)) {
      *error = F("That reminder date does not exist.");
      return false;
    }
  }
  memcpy(reminders, next, sizeof(Reminder) * size);
  *reminderCount = size;
  return true;
}

bool messageForm(const char* text, const char* minutes, char* out, uint8_t* minutesOut, FlashText* error) {
  char clean[REMINDER_TEXT_SIZE];
  size_t length = text ? fontSafeText(clean, sizeof(clean), text) : 0;
  if (length == 0 || length > REMINDER_TEXT_SIZE - 1) {
    *error = F("Type a message of 1 to 32 characters.");
    return false;
  }
  uint32_t number = 0;
  if (minutes && *minutes && !readNumber(minutes, 60, &number)) {
    *error = F("Repeat it for 0 to 60 minutes.");
    return false;
  }
  memcpy(out, clean, REMINDER_TEXT_SIZE);
  *minutesOut = (uint8_t)number;
  return true;
}

// ----------------------------------------------------------------------------
// Pins
// ----------------------------------------------------------------------------

bool applyPinsForm(const FormField* fields, uint8_t count, PinChip chip, const int8_t* inUse, const int8_t* board,
                   int8_t* saved, char* error, size_t errorSize) {
  int8_t chosen[PIN_ROLES];
  for (uint8_t role = 0; role < PIN_ROLES; role++) {
    chosen[role] = inUse[role];
    const char* text = formValue(fields, count, pinRoleKey((PinRole)role));
    if (!text) continue;
    uint32_t pin;
    if (!readNumber(text, 63, &pin)) {
      formatText(error, errorSize, "The %s pin is a GPIO number.", pinRoleName((PinRole)role));
      return false;
    }
    chosen[role] = (int8_t)pin;
  }
  PinRole role, other;
  switch (pinsCheck(chip, chosen, board, &role, &other)) {
    case PINS_NOT_ALLOWED:
      formatText(error, errorSize, "GPIO %d cannot be the %s pin on this board.", chosen[role], pinRoleName(role));
      return false;
    case PINS_TWICE:
      formatText(error, errorSize, "The %s and the %s are both on GPIO %d.", pinRoleName(role), pinRoleName(other),
               chosen[role]);
      return false;
    case PINS_OK:
      break;
  }
  pinsToSave(chosen, board, saved);
  return true;
}

bool parsePhoneTime(const char* text, uint32_t* utc2000, uint16_t* millisPart, FlashText* error) {
  uint64_t ms = 0;
  bool ok = text && *text && strlen(text) <= 15;
  for (const char* p = text; ok && *p; p++) {
    ok = *p >= '0' && *p <= '9';
    ms = ms * 10 + (uint64_t)(*p - '0');
  }
  // From 1 January of FIRST_YEAR, the same limit as the GPS time, to the end of 32 bit seconds from 2000
  uint64_t seconds = ms / 1000;
  uint64_t first = SECONDS_1970_TO_2000 + secondsSince2000(FIRST_YEAR, 1, 1, 0, 0, 0);
  if (!ok || seconds < first || seconds - SECONDS_1970_TO_2000 > 0xFFFFFFFFULL) {
    *error = F("That is not a time from the phone.");
    return false;
  }
  *utc2000 = (uint32_t)(seconds - SECONDS_1970_TO_2000);
  *millisPart = (uint16_t)(ms % 1000);
  return true;
}
