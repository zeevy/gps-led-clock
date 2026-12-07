/**
 * @file WebForm.h
 * @brief Reads the forms the web UI posts: the settings, the alarms, the reminders, a
 * message, the Wi-Fi network, the pins and the time from the phone (tested on the PC)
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
const uint16_t CHANGED_HA = 0x100;         // Home Assistant: on or off, the broker or its login

/**
 * @brief Applies a POST /api/settings form (docs/web-api.md lists the fields)
 * @param changed the CHANGED_ bits of the values that differ now
 * @param error why the form was refused
 * @return false when a field is wrong: then nothing changed
 */
bool applySettingsForm(const FormField* fields, uint8_t count, Settings* settings, bool* is24Hour,
                       uint16_t* changed, const char** error);

/**
 * @brief Applies a POST /api/ha form: on, host, port, user and password, each only when
 * sent. An empty password means none. Turning Home Assistant on turns power saving off.
 * @param changed CHANGED_HA, and CHANGED_POWER when power saving went off
 * @return false when a field is wrong: then nothing changed
 */
bool applyHaForm(const FormField* fields, uint8_t count, Settings* settings, uint16_t* changed, const char** error);

/**
 * @brief Reads a POST /api/alarms form, the whole list: n, then a0 to a(n-1), each
 * "hour,minute,days,on" with days as the bits of Events.h (Sunday is 1)
 * @param alarms room for SETTINGS_MAX_ALARMS
 * @return false with the reason when a field is wrong: then nothing changed
 */
bool applyAlarmsForm(const FormField* fields, uint8_t count, AlarmSetting* alarms, uint8_t* alarmCount,
                     const char** error);

/**
 * @brief Reads a POST /api/reminders form, the whole list: n, then r0 to r(n-1), each
 * "repeat,days,year,day,month,hour,minute,countdown,text" with repeat once, days,
 * monthly or yearly. The text comes last, so it may hold commas.
 * @param reminders room for SETTINGS_MAX_REMINDERS
 * @return false with the reason when a field is wrong: then nothing changed
 */
bool applyRemindersForm(const FormField* fields, uint8_t count, Reminder* reminders, uint8_t* reminderCount,
                        const char** error);

/**
 * @brief Reads a POST /api/message form
 * @param text 1 to 32 characters once cleaned with fontSafeText()
 * @param minutes how long it repeats, 0 to 60. nullptr or empty: 0, it scrolls once
 * @param out REMINDER_TEXT_SIZE bytes
 * @return false with the reason
 */
bool messageForm(const char* text, const char* minutes, char* out, uint8_t* minutesOut, const char** error);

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
 * @brief Reads a POST /api/pins form: din, clk, cs, gps, button, buzzer and ldr, each a
 * GPIO number. A pin not sent stays as it is.
 * @param inUse the pins the clock runs with now, in PinRole order
 * @param board the board's own pins
 * @param saved what to keep in Settings::pins: PIN_DEFAULT for each board pin
 * @param error why the form was refused, as the page shows it
 * @return false when a pin is wrong for its job or two jobs share a pin
 */
bool applyPinsForm(const FormField* fields, uint8_t count, PinChip chip, const int8_t* inUse, const int8_t* board,
                   int8_t* saved, char* error, size_t errorSize);

/**
 * @brief Reads the time a phone sent: Date.now(), milliseconds from 1970 in UTC
 * @param utc2000 UTC seconds from 2000-01-01
 * @param millisPart the milliseconds into that second
 * @return false with the reason for a value that is not a time from 2024 to 2135
 */
bool parsePhoneTime(const char* text, uint32_t* utc2000, uint16_t* millisPart, const char** error);

#endif // WEB_FORM_H
