/**
 * @file ImprovSerial.cpp
 * @brief Improv Wi-Fi on the USB serial port, for the install page
 * @license MIT
 */

#include "ImprovSerial.h"

#if HAS_WIFI

#include <Arduino.h>
#include <Improv.h>
#include <WebJson.h>
#include <string.h>

#if defined(ARDUINO_ARCH_ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

#include "ClockApi.h"
#include "WifiNet.h"

// The install page tells an update from a new install by this name: the same as in its manifest.json
static const char FIRMWARE_NAME[] = "gps-led-clock";

#if defined(ARDUINO_ARCH_ESP8266)
static const char CHIP[] = "ESP8266";
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
static const char CHIP[] = "ESP32-S2";
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
static const char CHIP[] = "ESP32-S3";
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
static const char CHIP[] = "ESP32-C3";
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
static const char CHIP[] = "ESP32-C6";
#else
static const char CHIP[] = "ESP32";
#endif

static Settings* settings = nullptr;
static ImprovReader reader;
static ImprovJoinWatch watch;
static bool joining = false;    // a network from the page is being tried
static bool scanAsked = false;  // the page waits for the networks around
static char oldName[WIFI_NAME_SIZE];  // the saved network, put back when the new one does not join
static char oldPassword[WIFI_PASSWORD_SIZE];

static void sendFrame(uint8_t type, const uint8_t* data, uint8_t length) {
  static uint8_t frame[11 + 255];
  size_t size = improvFrame(frame, sizeof(frame), type, data, length);
  if (size > 0) Serial.write(frame, size);
}

static void sendState(uint8_t state) {
  sendFrame(IMPROV_CURRENT_STATE, &state, 1);
}

static void sendError(uint8_t error) {
  sendFrame(IMPROV_ERROR_STATE, &error, 1);
}

static void sendResult(uint8_t command, const char* const* texts, uint8_t count) {
  uint8_t data[255];
  size_t length = improvResult(data, sizeof(data), command, texts, count);
  if (length > 0) sendFrame(IMPROV_RPC_RESULT, data, (uint8_t)length);
}

/** The clock's web page, for the "Visit device" button of the install page */
static void sendAddress(uint8_t command) {
  IPAddress address = WiFi.localIP();
  char url[24];
  snprintf(url, sizeof(url), "http://%u.%u.%u.%u", address[0], address[1], address[2], address[3]);
  const char* texts[] = { url };
  sendResult(command, texts, 1);
}

static void sendCurrentState() {
  if (joining) {
    sendState(IMPROV_PROVISIONING);
  } else if (netOnline()) {
    sendState(IMPROV_PROVISIONED);
    sendAddress(IMPROV_GET_STATE);
  } else {
    sendState(IMPROV_READY);
  }
}

/** Each network once, strongest first, as name, signal in dBm and "YES" when it needs a password. Then an empty result. */
static void sendNetworks() {
  uint8_t order[WIFI_NETS_MAX];
  uint8_t count = orderNetworks(netScanList(), order, WIFI_NETS_MAX);
  for (uint8_t i = 0; i < count; i++) {
    WifiNetView net;
    netScanNetwork(order[i], &net);
    char rssi[8];
    snprintf(rssi, sizeof(rssi), "%d", net.rssi);
    const char* texts[] = { net.ssid, rssi, net.lock ? "YES" : "NO" };
    sendResult(IMPROV_GET_NETWORKS, texts, 3);
  }
  sendResult(IMPROV_GET_NETWORKS, nullptr, 0);
}

static void startJoin(const ImprovCommand& command, uint32_t nowMs) {
  if (!validWifiLogin(command.ssid, command.password)) {
    sendError(IMPROV_CANNOT_CONNECT);  // a password of 1 to 7 characters, for example
    return;
  }
  if (!joining) {
    memcpy(oldName, settings->wifiName, WIFI_NAME_SIZE);
    memcpy(oldPassword, settings->wifiPassword, WIFI_PASSWORD_SIZE);
  }
  memset(settings->wifiName, 0, WIFI_NAME_SIZE);
  memset(settings->wifiPassword, 0, WIFI_PASSWORD_SIZE);
  strlcpy(settings->wifiName, command.ssid, WIFI_NAME_SIZE);
  strlcpy(settings->wifiPassword, command.password, WIFI_PASSWORD_SIZE);
  netWake(nowMs);         // with power saving on, the radio stays on
  netLoginChanged(true);  // the scroll after the join shows the PIN for the web page
  watch.start(nowMs);
  joining = true;
  sendState(IMPROV_PROVISIONING);
}

static void finishJoin(ImprovJoin result, uint32_t nowMs) {
  joining = false;
  if (result == IMPROV_JOIN_DONE) {
    clockSettingsChanged(0, clockIs24Hour());
    clockSaveSettingsNow();  // now, not 3 s later: the USB cable may be unplugged at once
    sendState(IMPROV_PROVISIONED);
    sendAddress(IMPROV_WIFI_SETTINGS);
  } else {
    memcpy(settings->wifiName, oldName, WIFI_NAME_SIZE);
    memcpy(settings->wifiPassword, oldPassword, WIFI_PASSWORD_SIZE);
    if (oldName[0] != '\0') netLoginChanged(false);  // back to the old network
    else netOpenHotspot(nowMs);  // a blank board: stop the join and open the hotspot again
    clockSettingsChanged(0, clockIs24Hour());  // a save in the meantime may have written the new one
    sendError(IMPROV_CANNOT_CONNECT);
    sendState(IMPROV_READY);
  }
  memset(oldPassword, 0, sizeof(oldPassword));
}

static void runCommand(uint32_t nowMs) {
  ImprovCommand command;
  if (!improvParseCommand(reader.data(), reader.length(), &command)) {
    sendError(IMPROV_BAD_RPC);
    return;
  }
  sendError(IMPROV_NO_ERROR);  // clears the last error on the page, as ESPHome does
  switch (command.id) {
    case IMPROV_WIFI_SETTINGS:
      startJoin(command, nowMs);
      break;
    case IMPROV_GET_STATE:
      sendCurrentState();
      break;
    case IMPROV_GET_INFO: {
      const char* texts[] = { FIRMWARE_NAME, FIRMWARE_VERSION, CHIP, netHostName() };
      sendResult(IMPROV_GET_INFO, texts, 4);
      break;
    }
    case IMPROV_GET_NETWORKS:
      netWake(nowMs);  // a scan needs the radio
      // While the clock joins, a scan stops the join on the D1 mini and the ESP32 refuses it.
      // Then the page gets the last list.
      if (netOnline() || netHotspotOpen()) netStartScan();
      scanAsked = true;
      break;
    default:
      sendError(IMPROV_UNKNOWN_RPC);
      break;
  }
  memset(command.password, 0, sizeof(command.password));
}

void improvBegin(Settings* saved) {
  settings = saved;
}

bool improvTakeByte(uint8_t byte, uint32_t nowMs) {
  ImprovFeed feed = reader.feed(byte, nowMs);
  if (feed == IMPROV_NOT_MINE) return false;
  if (feed == IMPROV_BAD_SUM) sendError(IMPROV_BAD_RPC);
  else if (feed == IMPROV_FRAME && reader.type() == IMPROV_RPC) runCommand(nowMs);
  return true;
}

void improvUpdate(uint32_t nowMs) {
  if (scanAsked && netScanState() != SCAN_BUSY) {
    scanAsked = false;
    sendNetworks();
  }
  if (joining) {
    ImprovJoin result = watch.update(nowMs, netLoginPending(), netOnline());
    if (result != IMPROV_JOIN_WAIT) finishJoin(result, nowMs);
  }
}

#endif
