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

/** @brief Adds the routes of the web UI. Call once, before the server starts. */
void webBegin(PageServer& server, const Settings* settings);

/** @brief GET / on the home network: the page, gzipped, with its ETag */
void webSendPage();

/** @brief Sends the live view to the open WebSockets (ESP32), and restarts when asked */
void webLoop(uint32_t nowMs);

/** @brief Closes the live WebSockets, before the server stops */
void webCloseLive();

#endif

#endif // WEB_UI_H
