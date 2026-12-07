/**
 * @file WebForm.h
 * @brief Reads the forms the web UI posts: the settings, the Wi-Fi network and the time
 * from the phone (tested on the PC)
 *
 * The web server gives the fields as name and value pairs. Each reader checks every
 * field before it changes anything, so a form with one bad field changes nothing.
 * The error texts go back to the page as they are.
 *
 * @license MIT
 */

#ifndef WEB_FORM_H
#define WEB_FORM_H

#include <stddef.h>
#include <stdint.h>

#include "Settings.h"

/** @brief One posted field */
struct FormField {
  const char* name;
  const char* value;
};

/** @brief The value of a field, or nullptr when it was not sent */
const char* formValue(const FormField* fields, uint8_t count, const char* name);

/**
 * @brief Copies text with only what the 5x7 font can show: printable ASCII. Curly quotes,
 * dashes, the ellipsis and the no-break space from a phone keyboard become plain ASCII,
 * and other characters are dropped.
 * @return the length of the whole cleaned text; more than size - 1 means it was cut short
 */
size_t fontSafeText(char* out, size_t size, const char* text);

// What applySettingsForm() changed, so the clock applies only that
const uint16_t CHANGED_ZONE = 0x01;
const uint16_t CHANGED_FORMAT = 0x02;      // 12/24 hour, kept at EEPROM address 0
const uint16_t CHANGED_BRIGHTNESS = 0x04;  // the brightness, its mode or the night hours
const uint16_t CHANGED_CHIME = 0x08;       // the chime, or the night hours it is quiet in
const uint16_t CHANGED_INFO = 0x10;
const uint16_t CHANGED_WELCOME = 0x20;
const uint16_t CHANGED_POWER = 0x40;
const uint16_t CHANGED_POSITION = 0x80;

/**
 * @brief Applies a POST /api/settings form (docs/web-api.md lists the fields)
 * @param changed the CHANGED_ bits of the values that differ now
 * @param error why the form was refused
 * @return false when a field is wrong: then nothing changed
 */
bool applySettingsForm(const FormField* fields, uint8_t count, Settings* settings, bool* is24Hour,
                       uint16_t* changed, const char** error);

/**
 * @brief The network to save from a POST /api/wifi form
 * @param password nullptr when the page sent none: the saved name keeps its saved
 * password, and a new name is an open network
 * @param name, pass the login to save, WIFI_NAME_SIZE and WIFI_PASSWORD_SIZE bytes
 * @return false with the reason when the name or the password does not fit the rules
 */
bool wifiFormLogin(const char* ssid, const char* password, const Settings& saved, char* name, char* pass,
                   const char** error);

/**
 * @brief Reads the time a phone sent: Date.now(), milliseconds from 1970 in UTC
 * @param utc2000 UTC seconds from 2000-01-01
 * @param millisPart the milliseconds into that second
 * @return false with the reason for a value that is not a time from 2024 to 2135
 */
bool parsePhoneTime(const char* text, uint32_t* utc2000, uint16_t* millisPart, const char** error);

#endif // WEB_FORM_H
