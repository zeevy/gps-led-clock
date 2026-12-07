/**
 * @file WebUi.h
 * @brief The web UI on the home network: the page, the API, the PIN and the live view
 *
 * docs/web-api.md lists the routes and every field. Anyone on the home Wi-Fi can look;
 * every change needs the PIN. The JSON writers and the form readers are in
 * lib/ClockLogic (WebJson.h, WebForm.h), with PC tests.
 *
 * WifiNet.cpp owns the one server on port 80. While the setup hotspot is open it serves
 * the setup page there, and these routes answer 404.
 *
 * @license MIT
 */

#ifndef WEB_UI_H
#define WEB_UI_H

#include "board.h"

#if HAS_WIFI

#if defined(ARDUINO_ARCH_ESP8266)
#include <ESP8266WebServer.h>
typedef ESP8266WebServer PageServer;
#else
#include <WebServer.h>
typedef WebServer PageServer;
#endif

#include <Settings.h>
#include <WebJson.h>

/** @brief Adds the routes of the web UI. Call once, before the server starts. */
void webBegin(PageServer& server, Settings* settings);

/** @brief GET / on the home network: the page, gzipped, with its ETag */
void webSendPage();

/** @brief Sends the live view to the open WebSockets (ESP32), and restarts when asked */
void webLoop(uint32_t nowMs);

/** @brief Closes the live WebSockets, before the server stops */
void webCloseLive();

// main.cpp gives these
/** @brief The clock part of the state: the time, the GPS, the alarm, the brightness and the matrix */
void clockStateView(StateView* view);
/** @brief The clock part of GET /api/system: the GPS counts and the light sensor */
void clockSystemView(SystemView* view);
/** @brief The clock part of GET /api/pins: the matrix modules */
void clockPinsView(PinsView* view);
/** @brief The time from the phone: it lasts until GPS or NTP time comes */
void clockSetPhoneTime(uint32_t utc2000, uint32_t secondStartMs);
/** @brief Saves a waiting settings change now, before a restart */
void clockSaveSettingsNow();
/** @brief A new alarm list: carries the state of each unchanged alarm, and saves */
void clockSetAlarms(const AlarmSetting* list, uint8_t count);
/** @brief A new reminder list: carries the cleared day of each unchanged reminder, and saves */
void clockSetReminders(const Reminder* list, uint8_t count);
/** @brief Beeps and scrolls a message once, or again and again for minutes */
void clockShowMessage(const char* text, uint8_t minutes);
/** @brief Stops the message */
void clockStopMessage();
/**
 * @brief The firmware upload: 0 to 100 draws its progress as a bar, which stays until the
 * restart. -1: the upload failed, and the clock shows again.
 */
void clockFirmwareProgress(int8_t percent);

#endif

#endif // WEB_UI_H
