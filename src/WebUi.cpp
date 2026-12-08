/**
 * @file WebUi.cpp
 * @brief The web UI routes, the PIN session and the live view (see WebUi.h)
 *
 * The PIN code, the session cookie and the live WebSocket follow the owner's tef668x
 * project (MIT).
 *
 * @license MIT
 */

#include "WebUi.h"

#if HAS_WIFI

#include <AccessPin.h>
#include <WebForm.h>
#include <WebJson.h>
#include <WebSocketText.h>

#include "ClockApi.h"
#include "Firmware.h"
#include "HaClient.h"
#include "WifiNet.h"
#include "web_page.h"
#include "core/web_limits.h"

#if defined(ARDUINO_ARCH_ESP8266)
#include <flash_hal.h>
#include <user_interface.h>

#include "core/web_read.h"
#else
#include <errno.h>
#include <esp_image_format.h>
#include <esp_mac.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <lwip/sockets.h>
#include <mbedtls/sha1.h>
#include <soc/soc_caps.h>
#endif

static const uint32_t SESSION_MS = 30 * 60 * 1000UL;  // a sign in lasts 30 minutes
static const char SESSION_COOKIE[] = "gcsid=";
static const uint32_t RESTART_DELAY_MS = 1000;        // the reply gets out first
static const uint8_t FORM_FIELDS_MAX = 16;

static PageServer* server = nullptr;
static Settings* settings = nullptr;

static AccessPinGate gate;

// Up to 4 browsers stay signed in. A fifth sign in ends the oldest one.
static const uint8_t SESSIONS = 4;
struct WebSession {
  char token[33];  // 128 random bits as 32 hex digits, empty when the slot is free
  uint32_t startMs;
};
static WebSession sessions[SESSIONS];

static bool restartDue = false;
static uint32_t restartAtMs = 0;

// One reply at a time: the server answers one request, then the live view sends.
// The Wi-Fi reply lists only the networks that fit (writeWifiJson).
static char reply[2048];

// ----------------------------------------------------------------------------
// Replies
// ----------------------------------------------------------------------------

static void sendText(int code, const char* text) {
  server->sendHeader("Cache-Control", "no-store");
  server->send(code, "text/plain", text);
}

static void sendJson(const JsonOut& out) {
  if (!out.ok()) {
    sendText(500, "The reply did not fit.");
    return;
  }
  server->sendHeader("Cache-Control", "no-store");
  server->setContentLength(out.length());
  server->send(200, "application/json", "");
  server->sendContent(out.json(), out.length());
}

/** While the hotspot is open only the setup page answers. */
static bool onHomeNetwork() {
  if (!netHotspotOpen()) return true;
  sendText(404, "Not found");
  return false;
}

// ----------------------------------------------------------------------------
// PIN and session
// ----------------------------------------------------------------------------

static void endSessions() {
  for (WebSession& session : sessions) session.token[0] = '\0';
}

static bool sameText(const char* a, const char* b, size_t length) {
  uint8_t differ = 0;  // every byte is compared, so the time does not tell how much was right
  for (size_t i = 0; i < length; i++) differ |= (uint8_t)(a[i] ^ b[i]);
  return differ == 0;
}

static bool signedIn() {
  uint32_t now = millis();
  bool any = false;
  for (WebSession& session : sessions) {
    if (session.token[0] != '\0' && now - session.startMs >= SESSION_MS) session.token[0] = '\0';
    any = any || session.token[0] != '\0';
  }
  if (!any || !server->hasHeader("Cookie")) return false;
  String cookie = server->header("Cookie");
  // The name at the start or after a "; ", so a cookie named xgcsid is not taken for ours
  int at = cookie.startsWith(SESSION_COOKIE) ? 0 : cookie.indexOf(String("; ") + SESSION_COOKIE);
  if (at < 0) return false;
  if (at > 0) at += 2;
  String token = cookie.substring(at + sizeof(SESSION_COOKIE) - 1);
  int end = token.indexOf(';');
  if (end >= 0) token = token.substring(0, end);
  if (token.length() != 32) return false;
  bool match = false;
  for (const WebSession& session : sessions) {
    // Every slot is compared, so the time does not tell which one matched
    match = (session.token[0] != '\0' && sameText(token.c_str(), session.token, 32)) || match;
  }
  return match;
}

static bool requirePin() {
  if (signedIn()) return true;
  sendText(403, "Enter the PIN first.");
  return false;
}

static void sendSignedIn() {
  uint32_t now = millis();
  WebSession* slot = &sessions[0];  // a free slot, else the oldest
  for (WebSession& session : sessions) {
    if (session.token[0] == '\0') {
      slot = &session;
      break;
    }
    if (now - session.startMs > now - slot->startMs) slot = &session;
  }
  snprintf_P(slot->token, sizeof(slot->token), PSTR("%08lx%08lx%08lx%08lx"), (unsigned long)hardwareRandom(),
             (unsigned long)hardwareRandom(), (unsigned long)hardwareRandom(), (unsigned long)hardwareRandom());
  slot->startMs = now;
  char cookie[96];
  snprintf_P(cookie, sizeof(cookie), PSTR("%s%s; Path=/; Max-Age=%lu; HttpOnly; SameSite=Strict"), SESSION_COOKIE,
             slot->token, (unsigned long)(SESSION_MS / 1000));
  server->sendHeader("Set-Cookie", cookie);
  sendText(200, "Signed in.");
}

static void handleAuth() {
  if (!onHomeNetwork()) return;
  uint32_t now = millis();
  if (gate.isLocked(now)) {
    char wait[12];
    snprintf_P(wait, sizeof(wait), PSTR("%lu"), (unsigned long)((gate.retryAfterMs(now) + 999) / 1000));
    server->sendHeader("Retry-After", wait);
    sendText(429, "Too many wrong PINs. Try again later.");
    return;
  }
  uint32_t given = 0;
  if (!accessPinParse(server->arg("pin").c_str(), &given)) {
    gate.check(settings->webPin, settings->webPin + 1, now);  // counts as wrong, or the length check is a free guess
    sendText(400, "A PIN is 6 digits.");
    return;
  }
  if (settings->webPin == NO_PIN || !gate.check(settings->webPin, given, now)) {
    sendText(403, "That PIN is not right.");
    return;
  }
  sendSignedIn();
}

static void handleSession() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  out.beginObject();
  out.boolean("in", signedIn());
  out.endObject();
  sendJson(out);
}

static void handlePin() {
  if (!onHomeNetwork() || !requirePin()) return;
  uint32_t pin = 0;
  if (!accessPinParse(server->arg("pin").c_str(), &pin)) {
    sendText(400, "A PIN is 6 digits.");
    return;
  }
  settings->webPin = pin;
  clockSettingsChanged(0, clockIs24Hour());
  endSessions();
  gate.reset();
  server->sendHeader("Set-Cookie", "gcsid=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
  sendText(200, "PIN changed. Sign in again with the new PIN.");
}

// ----------------------------------------------------------------------------
// Reads
// ----------------------------------------------------------------------------

void webSendPage() {
  server->sendHeader("Cache-Control", "no-cache");  // asked again each time: a new firmware brings a new page
  server->sendHeader("ETag", kWebPageEtag);
  if (server->header("If-None-Match") == kWebPageEtag) {
    server->send(304, "text/plain", "");
    return;
  }
  server->sendHeader("Content-Encoding", "gzip");
  server->send_P(200, "text/html", (PGM_P)kWebPageGz, kWebPageGzLen);
}

static void writeState(JsonOut& out) {
  StateView view = {};
  view.version = FIRMWARE_VERSION;
  view.board = FIRMWARE_BOARD;
  view.upSeconds = uptimeSeconds();
  view.freeHeap = freeHeap();
#if defined(ARDUINO_ARCH_ESP32)
  view.live = true;
#endif
  clockStateView(&view);
  netFillState(&view);
  writeStateJson(out, view);
}

static void handleState() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  writeState(out);
  sendJson(out);
}

static void handleSettings() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  writeSettingsJson(out, *settings, clockIs24Hour());
  sendJson(out);
}

static uint8_t scanOrder[WIFI_NETS_MAX];

static bool scanNetAt(void*, uint8_t place, WifiNetView* net) {
  netScanNetwork(scanOrder[place], net);
  return true;
}

static void handleWifi() {
  if (!onHomeNetwork()) return;
  StateView state = {};
  netFillState(&state);
  WifiView view;
  view.ssid = settings->wifiName;
  view.state = state.wifi;
  view.ip = state.ip;
  view.host = state.host;
  view.rssi = state.rssi;
  view.scan = netScanState();
  view.netCount = view.scan == SCAN_DONE ? orderNetworks(netScanList(), scanOrder, WIFI_NETS_MAX) : 0;
  view.netAt = scanNetAt;
  view.context = nullptr;
  JsonOut out(reply, sizeof(reply));
  writeWifiJson(out, view);
  sendJson(out);
}

// ----------------------------------------------------------------------------
// The board, for GET /api/system
// ----------------------------------------------------------------------------

#if defined(ARDUINO_ARCH_ESP8266)

static uint8_t resetView() {
  switch (ESP.getResetInfoPtr()->reason) {
    case REASON_DEFAULT_RST: return RESET_POWER_ON;
    case REASON_SOFT_RESTART: return RESET_RESTART;
    case REASON_EXCEPTION_RST: return RESET_PANIC;
    case REASON_WDT_RST:
    case REASON_SOFT_WDT_RST: return RESET_WATCHDOG;
    case REASON_DEEP_SLEEP_AWAKE: return RESET_DEEP_SLEEP;
    case REASON_EXT_SYS_RST: return RESET_PIN;
    default: return RESET_UNKNOWN;
  }
}

static void fillChip(SystemView* view) {
  // Read once: they do not change while the firmware runs
  static uint32_t appSize = 0;
  static uint32_t appSlot = 0;
  static uint16_t flashMhz = 0;
  static char core[16];
  if (appSize == 0) {
    appSize = ESP.getSketchSize();
    // The firmware runs from the first 1 MB of flash, from 0x1010 (the eagle.flash
    // linker scripts), and ends before the file system. 1044464 bytes on the D1 mini,
    // the same top PlatformIO shows after a build.
    uint32_t end = FS_start - 0x40200000;
    appSlot = (end < 0x100000 ? end : 0x100000) - 0x1010;
    flashMhz = ESP.getFlashChipSpeed() / 1000000;
    strlcpy(core, ESP.getCoreVersion().c_str(), sizeof(core));
  }
  view->chip = "ESP8266EX";
  view->revision = NO_REVISION;
  view->cores = 1;
  view->cpuMhz = ESP.getCpuFreqMHz();
  view->temperature = NAN;  // it has no sensor
  view->flashSize = ESP.getFlashChipRealSize();
  view->flashMhz = flashMhz;
  view->heapSize = -1;  // the core does not tell these two
  view->heapMin = -1;
  view->heapBlock = ESP.getMaxFreeBlockSize();
  view->appSize = appSize;
  view->appSlot = appSlot;
  view->sdk = ESP.getSdkVersion();
  view->core = core;
  WiFi.macAddress(view->mac);
  view->reset = resetView();
}

#else

#if CONFIG_IDF_TARGET_ESP32
extern "C" uint8_t temprature_sens_read();  // in the core's libraries, with this spelling
#endif

static float chipTemperature() {
#if CONFIG_IDF_TARGET_ESP32
  // Read as the core's temperatureRead() does, in F. Chips without the sensor read 128.
  uint8_t raw = temprature_sens_read();
  return raw == 128 ? NAN : (raw - 32) / 1.8f;
#elif SOC_TEMP_SENSOR_SUPPORTED
  return temperatureRead();  // starts the sensor on the first call, NAN when that fails
#else
  return NAN;
#endif
}

static uint8_t resetView() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return RESET_POWER_ON;
    case ESP_RST_SW: return RESET_RESTART;
    case ESP_RST_PANIC:
    case ESP_RST_CPU_LOCKUP: return RESET_PANIC;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return RESET_WATCHDOG;
    case ESP_RST_BROWNOUT:
    case ESP_RST_PWR_GLITCH: return RESET_BROWNOUT;
    case ESP_RST_DEEPSLEEP: return RESET_DEEP_SLEEP;
    case ESP_RST_EXT: return RESET_PIN;
    case ESP_RST_USB: return RESET_USB;
    default: return RESET_UNKNOWN;
  }
}

static void fillChip(SystemView* view) {
  // Read once: they do not change while the firmware runs
  static bool known = false;
  static uint32_t appSize = 0;
  static uint32_t appSlot = 0;
  static uint16_t flashMhz = 0;
  if (!known) {
    known = true;
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (running) {
      appSlot = running->size;
      // Reads only the firmware's segment headers. getSketchSize() would read and hash
      // all of it, which holds the loop.
      const esp_partition_pos_t place = { running->address, running->size };
      esp_image_metadata_t image;
      if (esp_image_get_metadata(&place, &image) == ESP_OK) appSize = image.image_len;
    }
    flashMhz = ESP.getFlashChipSpeed() / 1000000;
  }
  view->chip = ESP.getChipModel();
  view->revision = ESP.getChipRevision();
  view->cores = ESP.getChipCores();
  view->cpuMhz = ESP.getCpuFreqMHz();
  view->temperature = chipTemperature();
  view->flashSize = ESP.getFlashChipSize();
  view->flashMhz = flashMhz;
  view->psramSize = ESP.getPsramSize();
  view->psramFree = ESP.getFreePsram();
  view->heapSize = ESP.getHeapSize();
  view->heapMin = ESP.getMinFreeHeap();
  view->heapBlock = ESP.getMaxAllocHeap();
  view->appSize = appSize;
  view->appSlot = appSlot;
  view->sdk = ESP.getSdkVersion();
  view->core = ESP.getCoreVersion();
  esp_read_mac(view->mac, ESP_MAC_WIFI_STA);
  view->reset = resetView();
}

#endif

static void handleSystem() {
  if (!onHomeNetwork()) return;
  SystemView view = {};
  fillChip(&view);
  fwFillSystem(&view);
  view.freeHeap = freeHeap();
  view.gpsBaud = GPS_BAUD;
  clockSystemView(&view);
  JsonOut out(reply, sizeof(reply));
  writeSystemJson(out, view);
  sendJson(out);
}

static void handlePins() {
  if (!onHomeNetwork()) return;
  PinsView view = { PIN_CHIP, pinsNow(), BOARD_PINS, fwOnTrial(), 0 };
  clockPinsView(&view);
  JsonOut out(reply, sizeof(reply));
  writePinsJson(out, view);
  sendJson(out);
}

// ----------------------------------------------------------------------------
// Changes
// ----------------------------------------------------------------------------

/**
 * Copies the posted fields into store, so they stay valid while a form reader checks them.
 * @return how many there are, or -1 when they do not fit
 */
static int readForm(FormField* fields, char* store, size_t size) {
  size_t used = 0;
  int count = 0;
  for (int i = 0; i < server->args(); i++) {
    String name = server->argName(i);
    if (name == "plain") continue;  // the whole body, which the server also gives as a field
    String value = server->arg(i);
    size_t need = name.length() + value.length() + 2;
    if (count >= FORM_FIELDS_MAX || used + need > size) return -1;
    memcpy(store + used, name.c_str(), name.length() + 1);
    fields[count].name = store + used;
    used += name.length() + 1;
    memcpy(store + used, value.c_str(), value.length() + 1);
    fields[count].value = store + used;
    used += value.length() + 1;
    count++;
  }
  return count;
}

/**
 * Reads the posted form into fields. Sends 413 when it does not fit.
 * @return how many fields, or -1 after the 413
 */
static int readFormOr413(FormField* fields) {
  int count = readForm(fields, reply, sizeof(reply));
  if (count < 0) sendText(413, "Too much in one form.");
  return count;
}

static void handleSettingsChange() {
  if (!onHomeNetwork() || !requirePin()) return;
  FormField fields[FORM_FIELDS_MAX];
  int count = readFormOr413(fields);
  if (count < 0) return;
  bool format24 = clockIs24Hour();
  uint16_t changed = 0;
  const char* error = nullptr;
  if (!applySettingsForm(fields, (uint8_t)count, settings, &format24, &changed, &error)) {
    sendText(400, error);
    return;
  }
  clockSettingsChanged(changed, format24);
  sendText(200, "Saved.");
}

static void handleHa() {
  if (!onHomeNetwork()) return;
  HaView view;
  haFillView(&view);
  JsonOut out(reply, sizeof(reply));
  writeHaJson(out, view);
  sendJson(out);
}

static void handleHaChange() {
  if (!onHomeNetwork() || !requirePin()) return;
  FormField fields[FORM_FIELDS_MAX];
  int count = readFormOr413(fields);
  if (count < 0) return;
  uint16_t changed = 0;
  const char* error = nullptr;
  if (!applyHaForm(fields, (uint8_t)count, settings, &changed, &error)) {
    sendText(400, error);
    return;
  }
  clockSettingsChanged(changed & CHANGED_POWER, clockIs24Hour());  // saves, and turns power saving off
  haSettingsSaved(changed & CHANGED_HA);  // a save also tries again at once
  sendText(200, "Saved.");
}

static void handleAlarms() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  writeAlarmsJson(out, settings->alarms, settings->alarmCount);
  sendJson(out);
}

static void handleReminders() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  writeRemindersJson(out, settings->reminders, settings->reminderCount);
  sendJson(out);
}

static void handleAlarmsChange() {
  if (!onHomeNetwork() || !requirePin()) return;
  FormField fields[FORM_FIELDS_MAX];
  int count = readFormOr413(fields);
  if (count < 0) return;
  AlarmSetting list[SETTINGS_MAX_ALARMS];
  uint8_t size = 0;
  const char* error = nullptr;
  if (!applyAlarmsForm(fields, (uint8_t)count, list, &size, &error)) {
    sendText(400, error);
    return;
  }
  clockSetAlarms(list, size);
  sendText(200, "Saved.");
}

static void handleRemindersChange() {
  if (!onHomeNetwork() || !requirePin()) return;
  FormField fields[FORM_FIELDS_MAX];
  int count = readFormOr413(fields);
  if (count < 0) return;
  Reminder list[MAX_REMINDERS];
  uint8_t size = 0;
  const char* error = nullptr;
  if (!applyRemindersForm(fields, (uint8_t)count, list, &size, &error)) {
    sendText(400, error);
    return;
  }
  clockSetReminders(list, size);
  sendText(200, "Saved.");
}

static void handleMessage() {
  if (!onHomeNetwork() || !requirePin()) return;
  char text[REMINDER_TEXT_SIZE];
  uint8_t minutes = 0;
  const char* error = nullptr;
  if (!messageForm(server->arg("text").c_str(), server->arg("minutes").c_str(), text, &minutes, &error)) {
    sendText(400, error);
    return;
  }
  clockShowMessage(text, minutes);
  sendText(200, "Showing.");
}

static void handleMessageStop() {
  if (!onHomeNetwork() || !requirePin()) return;
  clockStopMessage();
  sendText(200, "Stopped.");
}

static void handleTime() {
  if (!onHomeNetwork() || !requirePin()) return;
  uint32_t utc = 0;
  uint16_t ms = 0;
  const char* error = nullptr;
  if (!parsePhoneTime(server->arg("t").c_str(), &utc, &ms, &error)) {
    sendText(400, error);
    return;
  }
  clockSetPhoneTime(utc, millis() - ms);
  sendText(200, "Time set.");
}

static void handleScan() {
  if (!onHomeNetwork() || !requirePin()) return;
  netStartScan();
  sendText(200, "Scanning.");
}

static void handleWifiChange() {
  if (!onHomeNetwork() || !requirePin()) return;
  char name[WIFI_NAME_SIZE];
  char pass[WIFI_PASSWORD_SIZE];
  const char* error = nullptr;
  String ssid = server->arg("ssid");
  String password = server->arg("pass");
  bool typed = server->hasArg("pass");
  if (!wifiFormLogin(ssid.c_str(), typed ? password.c_str() : nullptr, *settings, name, pass, &error)) {
    sendText(400, error);
    return;
  }
  memcpy(settings->wifiName, name, WIFI_NAME_SIZE);
  memcpy(settings->wifiPassword, pass, WIFI_PASSWORD_SIZE);
  memset(pass, 0, sizeof(pass));
  clockSettingsChanged(0, clockIs24Hour());
  char text[WIFI_NAME_SIZE + 40];
  snprintf_P(text, sizeof(text), PSTR("Saved. The clock now joins %s."), name);
  sendText(200, text);
  netLoginChanged(false);  // after the reply has gone out
}

static void handleReboot() {
  if (!onHomeNetwork() || !requirePin()) return;
  if (fwOnTrial()) {
    // The bootloader takes any restart before the new firmware is kept as a failure
    sendText(409, "The new firmware is on trial, and a restart now brings the old one back. "
                  "Wait until it is kept, 10 seconds after it joins the Wi-Fi.");
    return;
  }
  sendText(200, "Restarting.");
  restartDue = true;
  restartAtMs = millis();
}

/** New pins are read only at the start, so a saved set restarts the clock. */
static void handlePinsChange() {
  if (!onHomeNetwork() || !requirePin()) return;
  if (fwOnTrial()) {
    sendText(409, "The new firmware is on trial, and the restart for new pins brings the old one back. "
                  "Wait until it is kept, 10 seconds after it joins the Wi-Fi.");
    return;
  }
  FormField fields[FORM_FIELDS_MAX];
  int count = readFormOr413(fields);
  if (count < 0) return;
  int8_t saved[PIN_ROLES];
  char error[80];
  if (!applyPinsForm(fields, (uint8_t)count, PIN_CHIP, pinsNow(), BOARD_PINS, saved, error, sizeof(error))) {
    sendText(400, error);
    return;
  }
  memcpy(settings->pins, saved, sizeof(saved));
  clockSettingsChanged(0, clockIs24Hour());  // webLoop() saves it before the restart
  sendText(200, "Saved. The clock restarts with the new pins.");
  restartDue = true;
  restartAtMs = millis();
}

// ----------------------------------------------------------------------------
// A new firmware: POST /api/firmware (Firmware.h). The ESP32 boards take the file
// as the plain body: the server hands it over in pieces of 1436 bytes, and refuses
// multipart (tools/patch_webserver.py). The D1 mini server has no such way, so its
// page sends a form, and the server hands over the file part in pieces of 2048 bytes.
// The piece handler checks the PIN at the first piece, so a stranger's file is not
// read. The done handler runs after the last piece and answers.
// ----------------------------------------------------------------------------

static bool uploadStarted = false;   // a file began in this request
static bool uploadAnswered = false;  // refused during the body: answered, and the connection closed
static bool uploadWritten = false;   // the whole file is written and checked
static uint16_t uploadStatus = 0;    // why it failed at the end, with the text in fwError()
static uint32_t uploadStartMs = 0;
static uint32_t uploadLength = 0;    // the whole body, for the progress, 0 when not known
static int8_t uploadPercent = -1;

/** An upload that does not end in a restart: drop what is written, and show the time again */
static void uploadStopped() {
  fwAbort();
  clockFirmwareProgress(-1);
  netStayAwake(false);
}

/** Refuses during the body: the answer, then the connection closes, so the server reads no more. */
static void refuseUpload(uint16_t status, const char* text) {
  uploadAnswered = true;
  uploadStopped();
  sendText(status, text);
  server->client().stop();
}

static void uploadBegin(long length) {
  bool again = uploadWritten;
  uploadStarted = true;
  uploadAnswered = false;
  uploadStatus = 0;
  uploadPercent = -1;
  if (netHotspotOpen()) return refuseUpload(404, "Not found");
  if (!signedIn()) return refuseUpload(403, "Enter the PIN first.");
  // A second file in one form: the first is written already
  if (again) return refuseUpload(400, "Send one firmware file at a time.");
#if defined(ARDUINO_ARCH_ESP8266)
  webRequestAllowUpload();
#endif
  uploadLength = length > 0 ? (uint32_t)length : 0;
  uint16_t status = fwStart(length);
  if (status != 0) return refuseUpload(status, fwError());
  uploadStartMs = millis();
  netStayAwake(true);
}

static void uploadPiece(const uint8_t* data, size_t size, uint32_t doneBytes) {
  if (!uploadStarted || uploadAnswered) return;
  if (millis() - uploadStartMs >= WEB_MAX_UPLOAD_MS) return refuseUpload(408, "The upload took too long.");
  uint16_t status = fwWrite(data, size);
  if (status != 0) return refuseUpload(status, fwError());
  int8_t percent = uploadLength > 0 ? (int8_t)((uint64_t)doneBytes * 100 / uploadLength) : 0;
  if (percent > 100) percent = 100;
  if (percent != uploadPercent) {
    uploadPercent = percent;
    clockFirmwareProgress(percent);
  }
}

static void uploadEnd() {
  if (!uploadStarted || uploadAnswered) return;
  uploadStatus = fwFinish();
  uploadWritten = uploadStatus == 0;
  if (!uploadWritten) {
    uploadStopped();
    return;
  }
  // The new firmware is set to start. The clock restarts into it even when the
  // request then fails and the done handler never runs.
  restartDue = true;
  restartAtMs = millis();
}

static void uploadBrokeOff() {
  if (uploadStarted && !uploadAnswered) uploadStopped();
  uploadStarted = false;
  uploadAnswered = false;
  uploadWritten = false;
}

#if defined(ARDUINO_ARCH_ESP8266)

static void handleFirmwarePiece() {
  HTTPUpload& upload = server->upload();
  switch (upload.status) {
    case UPLOAD_FILE_START: uploadBegin(0); uploadLength = upload.contentLength; break;
    case UPLOAD_FILE_WRITE: uploadPiece(upload.buf, upload.currentSize, upload.totalSize + upload.currentSize); break;
    case UPLOAD_FILE_END: uploadEnd(); break;
    default: uploadBrokeOff(); break;
  }
}

#else

static void handleFirmwarePiece() {
  HTTPRaw& raw = server->raw();
  switch (raw.status) {
    case RAW_START: uploadBegin(server->clientContentLength()); break;
    case RAW_WRITE:
      uploadPiece(raw.buf, raw.currentSize, raw.totalSize);
      delay(1);  // the idle task runs too, on the boards with one core
      break;
    case RAW_END: uploadEnd(); break;
    default: uploadBrokeOff(); break;
  }
}

#endif

static void handleFirmwareDone() {
  bool started = uploadStarted;
  bool answered = uploadAnswered;
  bool written = uploadWritten;
  uploadStarted = false;
  uploadAnswered = false;
  uploadWritten = false;
  if (answered) return;
  // The PIN was checked at the first piece. A sign in that ran out during the
  // upload does not undo a file that is written and set to start.
  if (written) {
    sendText(200, "Written. The clock restarts into the new firmware.");
    return;
  }
  uploadStopped();
  if (!onHomeNetwork() || !requirePin()) return;
  if (!started) {
    sendText(400, "No firmware file came.");  // a form without a file
    return;
  }
  sendText(uploadStatus != 0 ? uploadStatus : 500, fwError());
}

// ----------------------------------------------------------------------------
// The live view: a WebSocket on the ESP32 boards. The D1 mini page asks for the
// state once a second instead.
// ----------------------------------------------------------------------------

#if defined(ARDUINO_ARCH_ESP32)

static const uint8_t LIVE_PAGES_MAX = 2;   // a phone and a laptop. Each costs about 2 KB while open.
static const uint32_t LIVE_EVERY_MS = 500;

static NetworkClient pages[LIVE_PAGES_MAX];  // a free place holds a client with no socket
static uint32_t nextLiveMs = 0;

static bool isOpen(const NetworkClient& page) {
  return page.fd() >= 0;
}

static void drop(NetworkClient& page) {
  page.stop();
  page = NetworkClient();
}

/** A page that closed, or sent a close frame, gives its place back. Anything else it sends is dropped. */
static void readPage(NetworkClient& page) {
  uint8_t in[64];
  int n = recv(page.fd(), in, sizeof(in), MSG_DONTWAIT);
  if (n == 0 || (n < 0 && errno != EWOULDBLOCK && errno != EAGAIN) || wsIsClose(in, n > 0 ? (size_t)n : 0)) {
    drop(page);
  }
}

static int readPages() {
  int open = 0;
  for (NetworkClient& page : pages) {
    if (isOpen(page)) readPage(page);
    if (isOpen(page)) open++;
  }
  return open;
}

static void handleLive() {
  if (!onHomeNetwork()) return;
  char input[WS_HASH_INPUT_LENGTH + 1];
  if (server->header("Sec-WebSocket-Version") != "13" ||
      !wsHashInput(server->header("Sec-WebSocket-Key").c_str(), input, sizeof(input))) {
    sendText(400, "A WebSocket key and version 13 are needed.");
    return;
  }
  readPages();  // a page that reloaded may have closed its old socket
  int place = -1;
  for (int i = 0; i < LIVE_PAGES_MAX && place < 0; i++) {
    if (!isOpen(pages[i])) place = i;
  }
  if (place < 0) {
    sendText(503, "Two pages have the live view already.");
    return;
  }
  uint8_t digest[WS_DIGEST_LENGTH];
  if (mbedtls_sha1(reinterpret_cast<const unsigned char*>(input), strlen(input), digest) != 0) {
    sendText(500, "The handshake failed.");
    return;
  }
  char accept[WS_ACCEPT_LENGTH + 1];
  wsAcceptKey(digest, accept);
  char answer[160];
  int length = snprintf_P(answer, sizeof(answer),
                          PSTR("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                               "Connection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n"),
                          accept);
  // The server lets go of its copy of the connection when this returns; this copy keeps it open
  NetworkClient page = server->client();
  if (send(page.fd(), answer, length, MSG_DONTWAIT) != length) return;
  pages[place] = page;
  nextLiveMs = millis();  // the first state goes out at once
}

/** The whole frame now, or the page goes: waiting would hold the clock. */
static void sendFrame(NetworkClient& page, uint8_t* head, size_t headLength, const JsonOut& out) {
  struct iovec parts[2] = {
    { head, headLength },
    { const_cast<char*>(out.json()), out.length() },
  };
  struct msghdr message = {};
  message.msg_iov = parts;
  message.msg_iovlen = 2;
  if (sendmsg(page.fd(), &message, MSG_DONTWAIT) != (int)(headLength + out.length())) drop(page);
}

static void liveLoop(uint32_t nowMs) {
  if ((int32_t)(nowMs - nextLiveMs) < 0 || readPages() == 0) return;
  nextLiveMs = nowMs + LIVE_EVERY_MS;
  JsonOut out(reply, sizeof(reply));
  writeState(out);
  uint8_t head[WS_HEADER_MAX];
  size_t headLength = wsTextHeader(out.length(), head);
  if (!out.ok() || headLength == 0) return;
  for (NetworkClient& page : pages) {
    if (isOpen(page)) sendFrame(page, head, headLength, out);
  }
}

void webCloseLive() {
  for (NetworkClient& page : pages) drop(page);
}

#else

static void liveLoop(uint32_t) {}

void webCloseLive() {}

#endif

void webLoop(uint32_t nowMs) {
  liveLoop(nowMs);
  if (restartDue && nowMs - restartAtMs >= RESTART_DELAY_MS) {
    clockSaveSettingsNow();
    ESP.restart();
  }
}

void webBegin(PageServer& pageServer, Settings* savedSettings) {
  server = &pageServer;
  settings = savedSettings;
  static const char* HEADERS[] = { "Cookie", "If-None-Match", "Sec-WebSocket-Key", "Sec-WebSocket-Version" };
  server->collectHeaders(HEADERS, sizeof(HEADERS) / sizeof(HEADERS[0]));

  server->on("/api/state", HTTP_GET, handleState);
  server->on("/api/settings", HTTP_GET, handleSettings);
  server->on("/api/settings", HTTP_POST, handleSettingsChange);
  server->on("/api/wifi", HTTP_GET, handleWifi);
  server->on("/api/wifi", HTTP_POST, handleWifiChange);
  server->on("/api/wifi/scan", HTTP_POST, handleScan);
  server->on("/api/session", HTTP_GET, handleSession);
  server->on("/api/auth", HTTP_POST, handleAuth);
  server->on("/api/pin", HTTP_POST, handlePin);
  server->on("/api/ha", HTTP_GET, handleHa);
  server->on("/api/ha", HTTP_POST, handleHaChange);
  server->on("/api/alarms", HTTP_GET, handleAlarms);
  server->on("/api/alarms", HTTP_POST, handleAlarmsChange);
  server->on("/api/reminders", HTTP_GET, handleReminders);
  server->on("/api/reminders", HTTP_POST, handleRemindersChange);
  server->on("/api/message", HTTP_POST, handleMessage);
  server->on("/api/message/stop", HTTP_POST, handleMessageStop);
  server->on("/api/time", HTTP_POST, handleTime);
  server->on("/api/reboot", HTTP_POST, handleReboot);
  server->on("/api/system", HTTP_GET, handleSystem);
  server->on("/api/pins", HTTP_GET, handlePins);
  server->on("/api/pins", HTTP_POST, handlePinsChange);
  server->on("/api/firmware", HTTP_POST, handleFirmwareDone, handleFirmwarePiece);
#if defined(ARDUINO_ARCH_ESP32)
  server->on("/api/live", HTTP_GET, handleLive);
#endif
}

#endif
