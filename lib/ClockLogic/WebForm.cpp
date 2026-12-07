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

#include "Sun.h"

const char* formValue(const FormField* fields, uint8_t count, const char* name) {
  for (uint8_t i = 0; i < count; i++) {
    if (strcmp(fields[i].name, name) == 0) return fields[i].value;
  }
  return nullptr;
}

// ----------------------------------------------------------------------------
// Text
// ----------------------------------------------------------------------------

/**
 * What a character from a phone keyboard becomes, or nullptr to drop it. The page
 * keeps the same list in web/src/data/format.js.
 */
static const char* plainFor(uint32_t code) {
  switch (code) {
    case 0x00A0: return " ";    // no-break space
    case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032: return "'";
    case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033: return "\"";
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return "-";
    case 0x2026: return "...";
    default: return nullptr;
  }
}

size_t fontSafeText(char* out, size_t size, const char* text) {
  size_t length = 0;
  const unsigned char* p = (const unsigned char*)text;
  while (*p) {
    // Read one UTF-8 character. A broken one is one dropped byte.
    uint32_t code = *p;
    int more = code >= 0xF0 ? 3 : code >= 0xE0 ? 2 : code >= 0xC0 ? 1 : 0;
    if (more) code &= 0x3F >> more;
    p++;
    for (int i = 0; i < more; i++) {
      if ((*p & 0xC0) != 0x80) {
        code = 0xFFFFFFFF;
        break;
      }
      code = (code << 6) | (*p++ & 0x3F);
    }
    const char* add = nullptr;
    char single[2] = { 0, 0 };
    if (code >= 0x20 && code <= 0x7E) {
      single[0] = (char)code;
      add = single;
    } else {
      add = plainFor(code);
    }
    for (; add && *add; add++) {
      if (length + 1 < size) out[length] = *add;
      length++;
    }
  }
  if (size > 0) out[length < size ? length : size - 1] = '\0';
  return length;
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

bool applySettingsForm(const FormField* fields, uint8_t count, Settings* settings, bool* is24Hour,
                       uint16_t* changed, const char** error) {
  Settings next = *settings;
  bool format24 = *is24Hour;
  uint16_t bits = 0;
  const char* value;
  uint32_t number;
  bool on;

  const char* zone = formValue(fields, count, "zone");
  const char* rule = formValue(fields, count, "rule");
  if (zone || rule) {
    if (!zone || !rule) {
      *error = "Send the zone and its rule together.";
      return false;
    }
    if (!validZone(zone, rule)) {
      *error = "Pick a time zone from the list.";
      return false;
    }
    note(&bits, CHANGED_ZONE, strcmp(zone, next.zoneName) != 0 || strcmp(rule, next.zoneRule) != 0);
    memset(next.zoneName, 0, ZONE_NAME_SIZE);
    memset(next.zoneRule, 0, ZONE_RULE_SIZE);
    strcpy(next.zoneName, zone);
    strcpy(next.zoneRule, rule);
  }

  if ((value = formValue(fields, count, "h24"))) {
    if (!readSwitch(value, &on)) {
      *error = "The time format is 1 for 24 hour or 0 for 12 hour.";
      return false;
    }
    note(&bits, CHANGED_FORMAT, on != format24);
    format24 = on;
  }

  static const char* const BRIGHTNESS_FIELDS[] = { "dayBri", "nightBri" };
  uint8_t* brightness[] = { &next.dayBrightness, &next.nightBrightness };
  for (uint8_t i = 0; i < 2; i++) {
    if ((value = formValue(fields, count, BRIGHTNESS_FIELDS[i]))) {
      if (!readNumber(value, 15, &number)) {
        *error = "The brightness is 0 to 15.";
        return false;
      }
      note(&bits, CHANGED_BRIGHTNESS, number != *brightness[i]);
      *brightness[i] = (uint8_t)number;
    }
  }

  if ((value = formValue(fields, count, "briMode"))) {
    static const char* const MODES[] = { "hours", "sun", "ldr" };  // BRIGHTNESS_HOURS, _SUN, _LDR
    uint8_t mode = BRIGHTNESS_MODES;
    for (uint8_t i = 0; i < BRIGHTNESS_MODES; i++) {
      if (strcmp(value, MODES[i]) == 0) mode = i;
    }
    if (mode == BRIGHTNESS_MODES) {
      *error = "The brightness mode is sun, hours or ldr.";
      return false;
    }
    note(&bits, CHANGED_BRIGHTNESS, mode != next.brightnessMode);
    next.brightnessMode = mode;
  }

  static const char* const HOUR_FIELDS[] = { "nightFrom", "nightTo" };
  uint8_t* hours[] = { &next.nightStartHour, &next.nightEndHour };
  for (uint8_t i = 0; i < 2; i++) {
    if ((value = formValue(fields, count, HOUR_FIELDS[i]))) {
      if (!readNumber(value, 23, &number)) {
        *error = "The night hours are 0 to 23.";
        return false;
      }
      note(&bits, CHANGED_BRIGHTNESS | CHANGED_CHIME, number != *hours[i]);
      *hours[i] = (uint8_t)number;
    }
  }

  if ((value = formValue(fields, count, "chime"))) {
    if (!readSwitch(value, &on)) {
      *error = "The chime is 1 for on or 0 for off.";
      return false;
    }
    note(&bits, CHANGED_CHIME, on != (next.hourlyChime != 0));
    next.hourlyChime = on ? 1 : 0;
  }

  if ((value = formValue(fields, count, "infoEvery"))) {
    if (!readNumber(value, INFO_EVERY_MAX_SECONDS, &number) || number < INFO_EVERY_MIN_SECONDS) {
      *error = "The info scroll comes every 30 to 3600 seconds.";
      return false;
    }
    note(&bits, CHANGED_INFO, number != next.infoEverySeconds);
    next.infoEverySeconds = (uint16_t)number;
  }

  if ((value = formValue(fields, count, "welcome"))) {
    char text[WELCOME_TEXT_SIZE];
    if (fontSafeText(text, sizeof(text), value) > WELCOME_TEXT_SIZE - 1) {
      *error = "The welcome text is at most 32 characters.";
      return false;
    }
    note(&bits, CHANGED_WELCOME, strcmp(text, next.welcomeText) != 0);
    memset(next.welcomeText, 0, WELCOME_TEXT_SIZE);
    strcpy(next.welcomeText, text);
  }

  if ((value = formValue(fields, count, "saving"))) {
    if (!readSwitch(value, &on)) {
      *error = "Power saving is 1 for on or 0 for off.";
      return false;
    }
    if (on && next.haOn) {
      *error = "Power saving stays off while Home Assistant is on.";
      return false;
    }
    note(&bits, CHANGED_POWER, on != (next.powerSaving != 0));
    next.powerSaving = on ? 1 : 0;
  }

  const char* lat = formValue(fields, count, "lat");
  const char* lon = formValue(fields, count, "lon");
  if (lat || lon) {
    if (!lat || !lon) {
      *error = "Send the latitude and the longitude together.";
      return false;
    }
    float latitude = NAN;
    float longitude = NAN;
    bool clear = lat[0] == '\0' && lon[0] == '\0';
    if (!clear && (!readFloat(lat, &latitude) || !readFloat(lon, &longitude) || !validPosition(latitude, longitude))) {
      *error = "The latitude is -90 to 90 and the longitude -180 to 180.";
      return false;
    }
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

bool applyHaForm(const FormField* fields, uint8_t count, Settings* settings, uint16_t* changed, const char** error) {
  Settings next = *settings;
  const char* value;
  uint32_t number;
  bool on;
  if ((value = formValue(fields, count, "host"))) {
    if (!validHost(value)) {
      *error = "The broker is a name or an IP address of up to 63 letters, digits, dots, dashes and underscores, not starting with a dot or a dash.";
      return false;
    }
    memset(next.haHost, 0, HA_HOST_SIZE);
    strcpy(next.haHost, value);
  }
  if ((value = formValue(fields, count, "port"))) {
    if (!readNumber(value, 65535, &number) || number == 0) {
      *error = "The port is 1 to 65535.";
      return false;
    }
    next.haPort = (uint16_t)number;
  }
  if ((value = formValue(fields, count, "user"))) {
    if (!validLogin(value)) {
      *error = "The user is up to 63 letters, digits and plain symbols.";
      return false;
    }
    memset(next.haUser, 0, HA_LOGIN_SIZE);
    strcpy(next.haUser, value);
  }
  if ((value = formValue(fields, count, "password"))) {
    if (!validLogin(value)) {
      *error = "The password is up to 63 letters, digits and plain symbols.";
      return false;
    }
    memset(next.haPassword, 0, HA_LOGIN_SIZE);
    strcpy(next.haPassword, value);
  }
  if ((value = formValue(fields, count, "on"))) {
    if (!readSwitch(value, &on)) {
      *error = "Home Assistant is 1 for on or 0 for off.";
      return false;
    }
    next.haOn = on ? 1 : 0;
  }
  if (next.haOn && next.haHost[0] == '\0') {
    *error = "Set the broker first.";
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
                   const char** error) {
  if (!ssid) ssid = "";
  if (!password) password = strcmp(ssid, saved.wifiName) == 0 ? saved.wifiPassword : "";
  if (!validWifiLogin(ssid, password)) {
    *error = "The network name needs 1 to 32 characters, and the password 8 to 63, or none for an open network.";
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

/** The list size from the field n, at most max. */
static bool readListSize(const FormField* fields, uint8_t count, uint8_t max, uint8_t* size, const char** error,
                         const char* tooMany) {
  uint32_t number = 0;
  if (!readNumber(formValue(fields, count, "n"), 255, &number)) {
    *error = "Send the list size as n.";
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
                     const char** error) {
  uint8_t size = 0;
  if (!readListSize(fields, count, SETTINGS_MAX_ALARMS, &size, error, "Up to 8 alarms.")) return false;
  AlarmSetting next[SETTINGS_MAX_ALARMS];
  for (uint8_t i = 0; i < size; i++) {
    char name[4] = { 'a', (char)('0' + i), '\0', '\0' };
    const char* value = formValue(fields, count, name);
    char copy[24];
    char* parts[4];
    uint32_t hour, minute, days, on;
    if (!value || strlen(value) >= sizeof(copy)) {
      *error = "Send each alarm as hour,minute,days,on.";
      return false;
    }
    strcpy(copy, value);
    if (splitAtCommas(copy, parts, 4) != 4 || !readNumber(parts[0], 255, &hour) ||
        !readNumber(parts[1], 255, &minute) || !readNumber(parts[2], 255, &days) || !readNumber(parts[3], 1, &on)) {
      *error = "Send each alarm as hour,minute,days,on.";
      return false;
    }
    if (hour > 23 || minute > 59) {
      *error = "An alarm time is 00:00 to 23:59.";
      return false;
    }
    if (days < 1 || days > EVERY_DAY) {
      *error = "Pick at least one day for each alarm.";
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
                        const char** error) {
  uint8_t size = 0;
  if (!readListSize(fields, count, SETTINGS_MAX_REMINDERS, &size, error, "Up to 8 reminders.")) return false;
  static const char* const FORM = "Send each reminder as repeat,days,year,day,month,hour,minute,countdown,text.";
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
    static const uint32_t MAX[7] = { EVERY_DAY, 2135, 31, 12, 23, 59, 255 };
    bool ok = splitAtCommas(copy, parts, 9) == 9;
    for (uint8_t k = 0; ok && k < 7; k++) ok = readNumber(parts[k + 1], 0xFFFF, &numbers[k]);
    if (!ok) {
      *error = FORM;
      return false;
    }
    if (numbers[4] > MAX[4] || numbers[5] > MAX[5]) {
      *error = "A reminder time is 00:00 to 23:59.";
      return false;
    }
    if (numbers[6] > MAX[6]) {
      *error = "The countdown is 0 to 255 days.";
      return false;
    }
    Reminder& reminder = next[i];
    memset(&reminder, 0, sizeof(reminder));
    const char* repeat = parts[0];
    if (strcmp(repeat, "days") == 0) {
      if (numbers[0] < 1 || numbers[0] > EVERY_DAY) {
        *error = "Pick at least one day for each weekly reminder.";
        return false;
      }
      reminder.repeat = (uint8_t)numbers[0];
    } else if (strcmp(repeat, "once") == 0) {
      reminder.repeat = ONCE;
      reminder.year = (uint16_t)(numbers[1] <= MAX[1] ? numbers[1] : 0);
    } else if (strcmp(repeat, "monthly") == 0) {
      reminder.repeat = MONTHLY;
    } else if (strcmp(repeat, "yearly") == 0) {
      reminder.repeat = YEARLY;
    } else {
      *error = "A reminder repeats once, days, monthly or yearly.";
      return false;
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
      *error = "Each reminder needs a text of 1 to 32 characters.";
      return false;
    }
    if (!validReminder(reminder)) {
      *error = "That reminder date does not exist.";
      return false;
    }
  }
  memcpy(reminders, next, sizeof(Reminder) * size);
  *reminderCount = size;
  return true;
}

bool messageForm(const char* text, const char* minutes, char* out, uint8_t* minutesOut, const char** error) {
  char clean[REMINDER_TEXT_SIZE];
  size_t length = text ? fontSafeText(clean, sizeof(clean), text) : 0;
  if (length == 0 || length > REMINDER_TEXT_SIZE - 1) {
    *error = "Type a message of 1 to 32 characters.";
    return false;
  }
  uint32_t number = 0;
  if (minutes && *minutes && !readNumber(minutes, 60, &number)) {
    *error = "Repeat it for 0 to 60 minutes.";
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
      snprintf(error, errorSize, "The %s pin is a GPIO number.", pinRoleName((PinRole)role));
      return false;
    }
    chosen[role] = (int8_t)pin;
  }
  PinRole role, other;
  switch (pinsCheck(chip, chosen, board, &role, &other)) {
    case PINS_NOT_ALLOWED:
      snprintf(error, errorSize, "GPIO %d cannot be the %s pin on this board.", chosen[role], pinRoleName(role));
      return false;
    case PINS_TWICE:
      snprintf(error, errorSize, "The %s and the %s are both on GPIO %d.", pinRoleName(role), pinRoleName(other),
               chosen[role]);
      return false;
    case PINS_OK:
      break;
  }
  pinsToSave(chosen, board, saved);
  return true;
}

bool parsePhoneTime(const char* text, uint32_t* utc2000, uint16_t* millisPart, const char** error) {
  static const uint64_t FIRST_MS = 1704067200000ULL;  // 2024-01-01, the same limit as the GPS time
  static const uint64_t SECONDS_1970_TO_2000 = 946684800ULL;
  uint64_t ms = 0;
  bool ok = text && *text && strlen(text) <= 15;
  for (const char* p = text; ok && *p; p++) {
    ok = *p >= '0' && *p <= '9';
    ms = ms * 10 + (uint64_t)(*p - '0');
  }
  uint64_t seconds = ms / 1000 - SECONDS_1970_TO_2000;
  if (!ok || ms < FIRST_MS || seconds > 0xFFFFFFFFULL) {
    *error = "That is not a time from the phone.";
    return false;
  }
  *utc2000 = (uint32_t)seconds;
  *millisPart = (uint16_t)(ms % 1000);
  return true;
}
