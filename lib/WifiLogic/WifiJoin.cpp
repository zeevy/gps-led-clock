/**
 * @file WifiJoin.cpp
 * @brief Wi-Fi joining, the setup hotspot and power saving (see WifiJoin.h)
 *
 * Times are compared as nowMs - startMs, so they work across the millis() wrap.
 *
 * @license MIT
 */

#include "WifiJoin.h"

#include <stdio.h>
#include <string.h>

#include "FlashText.h"

WifiAction WifiJoin::enter(WifiState state, uint32_t nowMs) {
  state_ = state;
  sinceMs_ = nowMs;
  switch (state) {
    case WIFI_STATE_JOINING:
    case WIFI_STATE_RETRYING:
      lastJoinMs_ = nowMs;
      return WIFI_DO_JOIN;
    case WIFI_STATE_HOTSPOT:
      lastRetryMs_ = nowMs;
      return WIFI_DO_OPEN_HOTSPOT;
    case WIFI_STATE_ONLINE:
      return WIFI_DO_CAME_ONLINE;
    default:
      return WIFI_DO_TURN_OFF;
  }
}

WifiAction WifiJoin::update(const WifiInput& in) {
  uint32_t now = in.nowMs;

  if (!in.radioWanted) {
    hotspotAsked_ = false;
    loginChanged_ = false;
    if (state_ == WIFI_STATE_OFF) return WIFI_DO_NOTHING;
    return enter(WIFI_STATE_OFF, now);
  }
  if (hotspotAsked_) {
    hotspotAsked_ = false;
    loginChanged_ = false;
    return enter(WIFI_STATE_HOTSPOT, now);
  }
  if (loginChanged_) {
    loginChanged_ = false;
    if (in.hasLogin) return enter(WIFI_STATE_RETRYING, now);
  }

  switch (state_) {
    case WIFI_STATE_OFF:
      return enter(in.hasLogin ? WIFI_STATE_JOINING : WIFI_STATE_HOTSPOT, now);

    case WIFI_STATE_JOINING:
      if (in.connected) return enter(WIFI_STATE_ONLINE, now);
      if (now - sinceMs_ >= WIFI_GIVE_UP_MS) return enter(WIFI_STATE_HOTSPOT, now);
      if (now - lastJoinMs_ >= WIFI_JOIN_AGAIN_MS) {
        lastJoinMs_ = now;
        return WIFI_DO_JOIN;
      }
      return WIFI_DO_NOTHING;

    case WIFI_STATE_ONLINE:
      // The board joins again by itself after a short drop. JOINING gives it 3 minutes.
      if (!in.connected) {
        state_ = WIFI_STATE_JOINING;
        sinceMs_ = now;
        lastJoinMs_ = now;
      }
      return WIFI_DO_NOTHING;

    case WIFI_STATE_HOTSPOT:
      if (!in.hasLogin) return WIFI_DO_NOTHING;
      if (in.hotspotPhones > 0) {
        if (now - sinceMs_ >= WIFI_PHONE_WAIT_MS) return enter(WIFI_STATE_RETRYING, now);  // the phone stays: try anyway
        lastRetryMs_ = now;  // someone is setting it up: do not pull the hotspot away
        return WIFI_DO_NOTHING;
      }
      if (now - lastRetryMs_ >= WIFI_HOTSPOT_RETRY_MS) return enter(WIFI_STATE_RETRYING, now);
      return WIFI_DO_NOTHING;

    case WIFI_STATE_RETRYING:
      if (in.connected) return enter(WIFI_STATE_ONLINE, now);
      if (now - sinceMs_ >= WIFI_RETRY_MS) return enter(WIFI_STATE_HOTSPOT, now);
      return WIFI_DO_NOTHING;
  }
  return WIFI_DO_NOTHING;
}

void PowerSaver::wake(uint32_t nowMs) {
  woken_ = true;
  wokenMs_ = nowMs;
}

bool PowerSaver::radioWanted(uint32_t nowMs, bool hasLogin, bool gpsTime, bool ntpGotTime) {
  if (!on_ || !hasLogin) return true;
  if (woken_ && nowMs - wokenMs_ >= POWER_SAVE_WAKE_MS) woken_ = false;

  if (ntpAwake_ && (ntpGotTime || gpsTime || nowMs - ntpMs_ >= NTP_WAKE_MS)) ntpAwake_ = false;
  if (!ntpAwake_ && !gpsTime && (!ntpTried_ || nowMs - ntpMs_ >= NTP_WAKE_EVERY_MS)) {
    ntpAwake_ = true;
    ntpTried_ = true;
    ntpMs_ = nowMs;
  }
  return woken_ || ntpAwake_;
}

void formatHotspotName(char* buf, size_t size, const uint8_t mac[6]) {
  formatText(buf, size, "gps-clock-setup-%02X%02X", mac[4], mac[5]);
}

void formatHostName(char* buf, size_t size, const uint8_t mac[6]) {
  formatText(buf, size, "gps-clock-%02x%02x", mac[4], mac[5]);
}

void formatHotspotPassword(char* buf, size_t size, uint32_t random) {
  formatText(buf, size, "%08lu", (unsigned long)(random % 100000000UL));
}

size_t htmlEscape(char* out, size_t size, const char* text) {
  if (size == 0) return 0;
  size_t length = 0;
  for (; *text; text++) {
    const char* entity = nullptr;
    switch (*text) {
      case '&': entity = "&amp;"; break;
      case '<': entity = "&lt;"; break;
      case '>': entity = "&gt;"; break;
      case '"': entity = "&quot;"; break;
      case '\'': entity = "&#39;"; break;
      default: break;
    }
    size_t add = entity ? strlen(entity) : 1;
    if (length + add >= size) break;
    if (entity) memcpy(out + length, entity, add);
    else out[length] = *text;
    length += add;
  }
  out[length] = '\0';
  return length;
}

uint8_t orderNetworks(const NetworkList& list, uint8_t* order, uint8_t max) {
  uint8_t chosen = 0;
  while (chosen < max) {
    // The strongest network not taken yet whose name is not taken yet
    int best = -1;
    for (uint8_t i = 0; i < list.count; i++) {
      if (!list.named(list.context, i)) continue;
      bool taken = false;
      for (uint8_t j = 0; j < chosen && !taken; j++) {
        taken = order[j] == i || list.sameName(list.context, order[j], i);
      }
      if (taken) continue;
      if (best < 0 || list.rssi(list.context, i) > list.rssi(list.context, (uint8_t)best)) best = i;
    }
    if (best < 0) break;
    order[chosen++] = (uint8_t)best;
  }
  return chosen;
}
