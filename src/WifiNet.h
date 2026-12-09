/**
 * @file WifiNet.h
 * @brief Wi-Fi on the ESP32 boards and the D1 mini: joining the saved network, the setup
 * hotspot with its page, the name on the network and the time from the internet (NTP)
 *
 * The rules for when to join, open the hotspot or turn the radio off are in
 * lib/WifiLogic/WifiJoin.h, with PC tests. This file makes the WiFi calls for them.
 * Nothing here waits for the network: a join, a scan and NTP run in the background.
 * Some WiFi calls still wait up to about 1 second when the radio switches, which the
 * GPS receive buffers cover. Call netUpdate() often, also during a scroll.
 *
 * @license MIT
 */

#ifndef WIFI_NET_H
#define WIFI_NET_H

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
#include <WifiJoin.h>

/** @brief Room for a Wi-Fi text to scroll: "gps-clock-1a2b.local 192.168.100.200 PIN 123456" is 47 characters */
const size_t NET_TEXT_SIZE = 72;

/** @brief Room for an IPv4 address as text: "255.255.255.255" and the end mark */
const size_t IP_TEXT_SIZE = 16;

/** @brief An IPv4 address as text, for example "192.168.1.20" */
void netIpText(const IPAddress& address, char* text);

/**
 * @brief Call once in setup(), after the settings are loaded
 * @param settings the network, the zone rule, the PIN and power saving are read from
 * here. Changes go through the clock calls in ClockApi.h and netSetLogin().
 * @param sendPage the web UI page: answers GET / on the home network. Without it "/"
 * answers 404 there.
 * @param closeKept closes the connections the web UI keeps open (pages that go out, live
 * views) before the server stops, when the radio switches. Can be nullptr.
 */
void netBegin(const Settings* settings, void (*sendPage)(), void (*closeKept)());

/**
 * @brief Runs the Wi-Fi rules, the web server and NTP. Call it often, at least every 100 ms.
 * @param gpsTime the GPS gives the time now. Then NTP is stopped.
 */
void netUpdate(uint32_t nowMs, bool gpsTime);

/**
 * @brief The one server on port 80, for the web UI routes. While the hotspot is open it
 * serves the setup page.
 */
PageServer& netServer();

/** @brief The 5 second hold: with power saving on, the radio comes on for 10 minutes */
void netWake(uint32_t nowMs);

/** @brief The 10 second hold: opens the setup hotspot */
void netOpenHotspot(uint32_t nowMs);

/** @brief Asks NTP for the time now, for the 'g' test command. Only while NTP runs. */
void netSyncNow();

/**
 * @brief Text to scroll once: the PIN after each start, the hotspot name and password
 * when it opens and every minute while it is open, or the address after joining a
 * network, with the PIN after a setup
 * @return false when there is nothing to scroll
 */
bool netTakeScroll(char* text, size_t size);

/** @brief What the 5 second hold scrolls: the name, the address and the PIN, or the hotspot */
void netStatusText(char* text, size_t size);

/** @brief The hotspot name and its password, for example "WIFI SETUP gps-clock-setup-1A2B PASSWORD 04817265" */
void netHotspotText(char* text, size_t size);

bool netHotspotOpen();

/** @brief Joined the home network */
bool netOnline();

/** @brief "gps-clock-1a2b": the name on the network, made in netBegin() */
const char* netHostName();

/**
 * @brief Keeps the radio awake while a firmware file comes, on the ESP32 boards. With
 * the modem sleep the ESP32 has by default, an upload took over 2 minutes at -79 dBm,
 * and 78 s without it at -83 dBm. Nothing on the D1 mini, which has no board to test.
 */
void netStayAwake(bool awake);

/**
 * @brief The time from NTP, once after each NTP sync
 * @param utcSeconds UTC seconds from 2000-01-01
 * @param secondStartMs millis() when that second started
 * @return false when NTP set no time since the last call
 */
bool netTakeNtpTime(uint32_t* utcSeconds, uint32_t* secondStartMs);

/** @brief The GPS time: sets the system clock, at most once a minute */
void netGpsTime(uint32_t utcSeconds, uint32_t nowMs);

/** @brief "off", "joining", "online", "hotspot" or "retrying", for the serial monitor and the web UI */
FlashText netStateName();

/** @brief The settings have a new zone rule */
void netZoneChanged();

/** @brief Power saving turned on or off in the web UI. On keeps the radio on for 10 minutes first. */
void netPowerSaving(bool on, uint32_t nowMs);

/**
 * @brief A new network from the setup page, the web UI or Improv: checks it and puts it in the
 * settings. The caller saves it with clockSaveLater() when it keeps it (Improv waits until the
 * join works), and starts the join with netLoginChanged().
 * @return false, with nothing changed, when the name or the password is not valid (WIFI_LOGIN_ERROR)
 */
bool netSetLogin(const char* name, const char* password);

/**
 * @brief The setup page, the web UI or the install page saved a new network: it is tried once the reply is out
 * @param showPin the scroll after the join also shows the web PIN
 */
void netLoginChanged(bool showPin);

/** @brief A new network is saved but not tried yet. Until then the board can still be on the old one. */
bool netLoginPending();

/** @brief The Wi-Fi part of the state: wifi, rssi, ip and host. ip points to a buffer here. */
void netFillState(StateView* view);

/** @brief Starts a scan for the Wi-Fi screen, in the background */
void netStartScan();

/** @brief SCAN_NONE, SCAN_BUSY or SCAN_DONE */
uint8_t netScanState();

/** @brief The networks of the last scan, for orderNetworks() */
NetworkList netScanList();

/** @brief One network of the last scan. The name stays valid until the next call. */
void netScanNetwork(uint8_t index, WifiNetView* net);

#endif

#endif // WIFI_NET_H
