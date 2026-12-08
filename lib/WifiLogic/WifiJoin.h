/**
 * @file WifiJoin.h
 * @brief When the Wi-Fi boards join the saved network, open the setup hotspot or
 * turn the radio off, with no hardware (tested on the PC)
 *
 * The rules, from #26:
 * - No saved network: the setup hotspot opens.
 * - A saved network: the clock joins it. After 3 minutes without joining, for example
 *   when the router is off, the hotspot opens. A router restart that is back within
 *   3 minutes does not open it.
 * - While the hotspot is open the clock tries the saved network again every 5 minutes,
 *   unless a phone is on the hotspot. A phone that stays on for 30 minutes no longer
 *   holds it back: a phone can join the hotspot again by itself and stay. The radio
 *   can be a hotspot or join a network, not both, so the hotspot is down for up to
 *   20 seconds during a try.
 * - Once it joins, the hotspot stays closed.
 * - The 10 second button hold opens the hotspot.
 * - Power saving turns the radio off between wake ups (see PowerSaver).
 *
 * The board code makes the WiFi calls for each WifiAction.
 *
 * @license MIT
 */

#ifndef WIFI_JOIN_H
#define WIFI_JOIN_H

#include <stddef.h>
#include <stdint.h>

const uint32_t WIFI_GIVE_UP_MS = 3 * 60 * 1000UL;        // joining this long without luck opens the hotspot
const uint32_t WIFI_JOIN_AGAIN_MS = 30 * 1000UL;         // while joining, start the join again this often
const uint32_t WIFI_HOTSPOT_RETRY_MS = 5 * 60 * 1000UL;  // the hotspot tries the saved network this often
const uint32_t WIFI_RETRY_MS = 20 * 1000UL;              // a try from the hotspot gives up after this
const uint32_t WIFI_PHONE_WAIT_MS = 30 * 60 * 1000UL;    // a phone on the hotspot holds the tries back at most this long

enum WifiAction : uint8_t {
  WIFI_DO_NOTHING,
  WIFI_DO_JOIN,          // close the hotspot and join the saved network
  WIFI_DO_OPEN_HOTSPOT,  // stop joining and open the setup hotspot
  WIFI_DO_CAME_ONLINE,   // just joined: start the name service, show the address
  WIFI_DO_TURN_OFF,      // radio off, for power saving
};

enum WifiState : uint8_t {
  WIFI_STATE_OFF,
  WIFI_STATE_JOINING,   // joining the saved network, up to WIFI_GIVE_UP_MS
  WIFI_STATE_ONLINE,
  WIFI_STATE_HOTSPOT,
  WIFI_STATE_RETRYING,  // a try from the hotspot, up to WIFI_RETRY_MS
};

struct WifiInput {
  uint32_t nowMs = 0;
  bool hasLogin = false;       // a network is saved
  bool connected = false;      // joined, with an address
  uint8_t hotspotPhones = 0;   // phones on the hotspot
  bool radioWanted = true;     // false in power saving between wake ups
};

class WifiJoin {
 public:
  /** @brief Call often, at least every second. @return what to do now */
  WifiAction update(const WifiInput& in);

  /** @brief The 10 second hold: the hotspot opens at the next update() */
  void openHotspot() { hotspotAsked_ = true; }

  /** @brief A new network was saved: the clock tries it at the next update() */
  void loginChanged() { loginChanged_ = true; }

  WifiState state() const { return state_; }

 private:
  WifiState state_ = WIFI_STATE_OFF;
  uint32_t sinceMs_ = 0;      // when this state started
  uint32_t lastJoinMs_ = 0;   // the last WIFI_DO_JOIN
  uint32_t lastRetryMs_ = 0;  // the hotspot's last try, or when it opened
  bool hotspotAsked_ = false;
  bool loginChanged_ = false;

  WifiAction enter(WifiState state, uint32_t nowMs);
};

const uint32_t POWER_SAVE_WAKE_MS = 10 * 60 * 1000UL;  // a button hold turns the radio on this long
const uint32_t NTP_WAKE_EVERY_MS = 30 * 60 * 1000UL;   // without GPS time, NTP runs this often, and the radio wakes for it
const uint32_t NTP_WAKE_MS = 2 * 60 * 1000UL;          // and stays on this long at most

/**
 * @brief Power saving: when the radio may be on.
 *
 * Off by default. When it is on, the radio is on only:
 * - while no network is saved, so the clock can be set up,
 * - for POWER_SAVE_WAKE_MS after a 5 or 10 second button hold,
 * - without GPS time, every NTP_WAKE_EVERY_MS until NTP gives the time, at most NTP_WAKE_MS.
 */
class PowerSaver {
 public:
  explicit PowerSaver(bool on) : on_(on) {}

  /** @brief A 5 or 10 second button hold */
  void wake(uint32_t nowMs);

  /**
   * @param gpsTime the GPS gives the time now
   * @param ntpGotTime NTP set the clock since the last call
   * @return true when the radio may be on
   */
  bool radioWanted(uint32_t nowMs, bool hasLogin, bool gpsTime, bool ntpGotTime);

  bool on() const { return on_; }

  /** @brief Power saving on or off, from the web UI */
  void setOn(bool on) { on_ = on; }

 private:
  bool on_;
  bool woken_ = false;      // a button hold turned the radio on
  uint32_t wokenMs_ = 0;
  bool ntpAwake_ = false;   // the radio is on for NTP
  bool ntpTried_ = false;   // there was an NTP wake up before
  uint32_t ntpMs_ = 0;      // when the last NTP wake up started
};

/** @brief "gps-clock-setup-1A2B": the hotspot name, from the last 2 bytes of the MAC address */
void formatHotspotName(char* buf, size_t size, const uint8_t mac[6]);

/** @brief "gps-clock-1a2b": the name on the network, so the clock is gps-clock-1a2b.local */
void formatHostName(char* buf, size_t size, const uint8_t mac[6]);

/** @brief 8 digits from a random number, for the hotspot password, for example "04817265" */
void formatHotspotPassword(char* buf, size_t size, uint32_t random);

/**
 * @brief Copies text with &, <, >, " and ' written as HTML entities, so a network
 * name shows as it is on the setup page. Cut short to fit, never in the middle of an entity.
 * @return the length written
 */
size_t htmlEscape(char* out, size_t size, const char* text);

/** @brief The networks of a scan, read through the caller's functions */
struct NetworkList {
  uint8_t count;
  int (*rssi)(void* context, uint8_t index);
  bool (*named)(void* context, uint8_t index);  // false for a hidden network
  bool (*sameName)(void* context, uint8_t a, uint8_t b);
  void* context;
};

const uint8_t WIFI_NETS_MAX = 20;

/**
 * @brief The order to show a scan in: strongest first, each name once (its strongest),
 * no hidden networks, at most max
 * @return how many indexes it wrote to order
 */
uint8_t orderNetworks(const NetworkList& list, uint8_t* order, uint8_t max);

#endif // WIFI_JOIN_H
