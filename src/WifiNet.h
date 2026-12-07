/**
 * @file WifiNet.h
 * @brief Wi-Fi on the ESP32 boards and the D1 mini: joining the saved network, the setup
 * hotspot with its page, the name on the network and the time from the internet (NTP)
 *
 * The rules for when to join, open the hotspot or turn the radio off are in
 * lib/ClockLogic/WifiJoin.h, with PC tests. This file makes the WiFi calls for them.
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

#include <Settings.h>

/**
 * @brief Call once in setup(), after the settings are loaded
 * @param settings the network name and password are read from here, and the setup page saves into it
 * @param is24Hour the time format now, for the setup page
 * @param setupSaved called when the setup page saved a network: save the settings and the time format
 */
void netBegin(Settings* settings, bool (*is24Hour)(), void (*setupSaved)(bool is24Hour));

/**
 * @brief Runs the Wi-Fi rules, the setup page and NTP. Call it often, at least every 100 ms.
 * @param gpsTime the GPS gives the time now. Then NTP is stopped.
 */
void netUpdate(uint32_t nowMs, bool gpsTime);

/** @brief The 5 second hold: with power saving on, the radio comes on for 10 minutes */
void netWake(uint32_t nowMs);

/** @brief The 10 second hold: opens the setup hotspot */
void netOpenHotspot(uint32_t nowMs);

/** @brief Asks NTP for the time now, for the 'g' test command. Only while NTP runs. */
void netSyncNow();

/**
 * @brief Text to scroll once: the hotspot name and password when it opens, or the
 * address after joining a network
 * @return false when there is nothing to scroll
 */
bool netTakeScroll(char* text, size_t size);

/** @brief What the 5 second hold scrolls: the name and the address, or the hotspot */
void netStatusText(char* text, size_t size);

/** @brief The hotspot name and its password, for example "WIFI SETUP gps-clock-setup-1A2B PASSWORD 04817265" */
void netHotspotText(char* text, size_t size);

bool netHotspotOpen();

/**
 * @brief The time from NTP, once after each NTP sync
 * @param utcSeconds UTC seconds from 2000-01-01
 * @param secondStartMs millis() when that second started
 * @return false when NTP set no time since the last call
 */
bool netTakeNtpTime(uint32_t* utcSeconds, uint32_t* secondStartMs);

/** @brief The GPS time: sets the system clock, at most once a minute */
void netGpsTime(uint32_t utcSeconds, uint32_t nowMs);

/** @brief "off", "joining", "online", "hotspot" or "retrying", for the serial monitor */
const char* netStateName();

#endif

#endif // WIFI_NET_H
