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
#include <FirmwareUpload.h>
#include <PageSend.h>
#include <WebForm.h>
#include <WebJson.h>
#include <WebOrigin.h>
#include <WebSession.h>
#include <WebSocketText.h>
#include <WifiJoin.h>

#include "ClockApi.h"
#include "Firmware.h"
#include "HaClient.h"
#include "WifiNet.h"
#include "board_info.h"
#include "web_page.h"
#include "core/web_limits.h"

#if defined(ARDUINO_ARCH_ESP8266)
#include "core/web_read.h"
#else
#include <errno.h>
#include <lwip/sockets.h>
#include <mbedtls/sha1.h>
#endif

static const uint32_t RESTART_DELAY_MS = 1000;        // the reply gets out first
static const uint8_t FORM_FIELDS_MAX = 16;

static PageServer* server = nullptr;
static const Settings* settings = nullptr;

static AccessPinGate gate;
static WebSessions sessions;

// Each change of a list adds one, so a page that read it before gets 409 (formVersionMatches).
// Starts at random, so a page from before a restart does not match by chance.
static uint32_t alarmsVersion = 0;
static uint32_t remindersVersion = 0;

static bool restartDue = false;
static uint32_t restartAtMs = 0;

// One reply at a time: the server answers one request, then the live view sends.
// The Wi-Fi reply lists only the networks that fit (writeWifiJson).
static char reply[2048];

// ----------------------------------------------------------------------------
// Replies
// ----------------------------------------------------------------------------

// A fixed text stays in flash: sendText(400, F("...")). A text built at run time is in RAM.
static void sendText(int code, const __FlashStringHelper* text) {
  server->sendHeader(F("Cache-Control"), F("no-store"));
  server->send_P(code, PSTR("text/plain"), reinterpret_cast<PGM_P>(text));
}

static void sendText(int code, const char* text) {
  server->sendHeader(F("Cache-Control"), F("no-store"));
  server->send(code, "text/plain", text);
}

static void sendJson(const JsonOut& out) {
  if (!out.ok()) {
    sendText(500, F("The reply did not fit."));
    return;
  }
  server->sendHeader(F("Cache-Control"), F("no-store"));
  server->setContentLength(out.length());
  server->send_P(200, PSTR("application/json"), PSTR(""));
  server->sendContent(out.json(), out.length());
}

/** From the home network, to the clock's address or name, from its own page or a tool (WebOrigin.h) */
static bool fromOwnPage() {
  if (netHotspotOpen()) return false;
  String host = server->hostHeader();
  if (!webHostAllowed(host.c_str(), netHostName())) return false;
  return !server->hasHeader(F("Origin")) || webOriginAllowed(server->header(F("Origin")).c_str(), host.c_str());
}

/** While the hotspot is open only the setup page answers. On the home network only the clock's own page. */
static bool onHomeNetwork() {
  if (netHotspotOpen()) {
    sendText(404, F("Not found"));
    return false;
  }
  if (fromOwnPage()) return true;
  sendText(403, F("Open the page at the clock's own address."));
  return false;
}

// ----------------------------------------------------------------------------
// PIN and session
// ----------------------------------------------------------------------------

static bool signedIn() {
  uint32_t now = millis();
  if (!sessions.anyOpen(now) || !server->hasHeader(F("Cookie"))) return false;
  String cookie = server->header(F("Cookie"));
  return sessions.isIn(cookie.c_str(), now);
}

static bool requirePin() {
  if (signedIn()) return true;
  sendText(403, F("Enter the PIN first."));
  return false;
}

static void sendSignedIn() {
  const uint32_t random[4] = { hardwareRandom(), hardwareRandom(), hardwareRandom(), hardwareRandom() };
  char cookie[WEB_SESSION_COOKIE_SIZE];
  sessions.open(random, millis(), cookie, sizeof(cookie));
  server->sendHeader(F("Set-Cookie"), cookie);
  sendText(200, F("Signed in."));
}

/**
 * Checks a typed PIN with the gate. Sends the refusal and returns false when it is not
 * the right one: 400 for not 6 digits, 403 with wrongText, 429 while locked.
 */
static bool rightPin(const char* typed, FlashText digitsText, FlashText wrongText) {
  uint32_t now = millis();
  switch (accessPinTry(gate, settings->webPin, typed, now)) {
    case PIN_RIGHT: return true;
    case PIN_NOT_6_DIGITS: sendText(400, digitsText); return false;
    case PIN_WRONG: sendText(403, wrongText); return false;
    default: break;
  }
  char wait[12];
  snprintf_P(wait, sizeof(wait), PSTR("%lu"), (unsigned long)((gate.retryAfterMs(now) + 999) / 1000));
  server->sendHeader(F("Retry-After"), wait);
  sendText(429, F("Too many wrong PINs. Try again later."));
  return false;
}

static void handleAuth() {
  if (!onHomeNetwork()) return;
  if (!rightPin(server->arg(F("pin")).c_str(), F("A PIN is 6 digits."), F("That PIN is not right."))) return;
  sendSignedIn();
}

static void handleLogout() {
  if (!onHomeNetwork()) return;
  if (server->hasHeader(F("Cookie"))) sessions.end(server->header(F("Cookie")).c_str(), millis());
  server->sendHeader(F("Set-Cookie"), webSessionEndCookie());
  sendText(200, F("Signed out."));
}

static void handleSession() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  out.beginObject();
  out.boolean(F("in"), signedIn());
  out.endObject();
  sendJson(out);
}

static void handlePin() {
  if (!onHomeNetwork() || !requirePin()) return;
  uint32_t pin = 0;
  if (!accessPinParse(server->arg(F("pin")).c_str(), &pin)) {
    sendText(400, F("A PIN is 6 digits."));
    return;
  }
  // The old PIN too, so a browser left signed in cannot change it. Wrong tries count
  // toward the same lock as the sign in.
  if (!rightPin(server->arg(F("old")).c_str(), F("The old PIN is 6 digits."), F("The old PIN is not right."))) return;
  clockSetWebPin(pin);
  clockSaveLater();
  sessions.endAll();
  gate.reset();
  server->sendHeader(F("Set-Cookie"), webSessionEndCookie());
  sendText(200, F("PIN changed. Sign in again with the new PIN."));
}

// ----------------------------------------------------------------------------
// The page, sent a piece at a time from webLoop() (PageSend.h)
// ----------------------------------------------------------------------------

#if defined(ARDUINO_ARCH_ESP32)
typedef NetworkClient PageClient;
#else
typedef WiFiClient PageClient;
#endif

static const uint8_t PAGE_SENDS_MAX = 2;  // a phone and a laptop loading it at the same time

struct PageReply {
  PageClient client;  // the server lets go of its copy when the handler returns; this one keeps the connection
  PageSend send;
};

static PageReply pageReplies[PAGE_SENDS_MAX];

// Cache-Control: asked again each time, as a new firmware brings a new page. Connection: close,
// as the connection ends with the page.
static size_t pageHead(char* out, size_t size) {
  int length = snprintf_P(out, size,
                          PSTR("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nCache-Control: no-cache\r\n"
                               "ETag: %s\r\nContent-Encoding: gzip\r\nContent-Length: %u\r\nConnection: close\r\n\r\n"),
                          kWebPageEtag, (unsigned)kWebPageGzLen);
  return length > 0 && (size_t)length < size ? (size_t)length : 0;
}

static const size_t PAGE_HEAD_SIZE = 192;

/** Offers bytes to the phone without waiting. Returns how many it took, or -1 when it has gone. */
static int offer(PageClient& client, const uint8_t* data, size_t length, bool inFlash) {
#if defined(ARDUINO_ARCH_ESP32)
  (void)inFlash;  // the ESP32 reads its flash like RAM
  int taken = send(client.fd(), data, length, MSG_DONTWAIT);
  if (taken >= 0) return taken;
  return errno == EWOULDBLOCK || errno == EAGAIN ? 0 : -1;
#else
  if (!client.connected()) return -1;
  size_t room = client.availableForWrite();  // a write that fits does not wait
  if (length > room) length = room;
  if (length == 0) return 0;
  return inFlash ? client.write_P(reinterpret_cast<PGM_P>(data), length) : client.write(data, length);
#endif
}

/** The last copy of the connection goes, so it closes after what the phone has not taken yet */
static void endPage(PageReply& reply) {
  reply.send.end();
  reply.client = PageClient();
}

static void sendPagePiece(PageReply& reply, uint32_t nowMs) {
  PagePiece piece = reply.send.next();
  if (piece.length > 0) {
    char head[PAGE_HEAD_SIZE];
    const uint8_t* data = kWebPageGz + piece.from;
    if (piece.head) {
      pageHead(head, sizeof(head));
      data = reinterpret_cast<const uint8_t*>(head) + piece.from;
    }
    int taken = offer(reply.client, data, piece.length, !piece.head);
    if (taken < 0) {
      endPage(reply);
      return;
    }
    reply.send.took((size_t)taken, nowMs);
  }
  if (reply.send.done() || reply.send.givesUp(nowMs)) endPage(reply);
}

static void pageLoop(uint32_t nowMs) {
  for (PageReply& reply : pageReplies) {
    if (reply.send.busy()) sendPagePiece(reply, nowMs);
  }
}

void webSendPage() {
  if (!onHomeNetwork()) return;
  if (server->header(F("If-None-Match")) == kWebPageEtag) {
    server->sendHeader(F("Cache-Control"), F("no-cache"));
    server->sendHeader(F("ETag"), kWebPageEtag);
    server->send_P(304, PSTR("text/plain"), PSTR(""));
    return;
  }
  PageReply* place = nullptr;
  for (PageReply& reply : pageReplies) {
    if (!reply.send.busy() && place == nullptr) place = &reply;
  }
  char head[PAGE_HEAD_SIZE];
  size_t headLength = pageHead(head, sizeof(head));
  if (place == nullptr || headLength == 0) {
    sendText(503, F("The clock is sending its page to two others. Load it again in a moment."));
    return;
  }
  uint32_t now = millis();
  place->client = server->client();
#if defined(ARDUINO_ARCH_ESP8266)
  place->client.setTimeout(0);  // the server's copy waits up to 5 s when a write finds no memory
#endif
  place->send.begin(headLength, kWebPageGzLen, now);
  sendPagePiece(*place, now);  // the first piece at once
}

// ----------------------------------------------------------------------------
// Reads
// ----------------------------------------------------------------------------

static void writeState(JsonOut& out) {
  StateView view = {};
  view.version = fwVersion();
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
  writeSettingsJson(out, *settings, clockIs24Hour(), clockCpuSpeeds());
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

static void handleSystem() {
  if (!onHomeNetwork()) return;
  SystemView view = {};
  boardFillSystem(&view);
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
 * The start of each form write: from the home network, signed in, and the posted form
 * read into fields. Sends 413 when it does not fit.
 * @return how many fields, or -1 when an answer has gone out
 */
static int readSignedInForm(FormField* fields) {
  if (!onHomeNetwork() || !requirePin()) return -1;
  int count = readForm(fields, reply, sizeof(reply));
  if (count < 0) sendText(413, F("Too much in one form."));
  return count;
}

static void handleSettingsChange() {
  FormField fields[FORM_FIELDS_MAX];
  int count = readSignedInForm(fields);
  if (count < 0) return;
  FlashText error = nullptr;
  if (!clockSettingsForm(fields, (uint8_t)count, &error)) {
    sendText(400, error);
    return;
  }
  sendText(200, F("Saved."));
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
  FormField fields[FORM_FIELDS_MAX];
  int count = readSignedInForm(fields);
  if (count < 0) return;
  FlashText error = nullptr;
  if (!clockHaForm(fields, (uint8_t)count, &error)) {
    sendText(400, error);
    return;
  }
  sendText(200, F("Saved."));
}

static void handleAlarms() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  writeAlarmsJson(out, settings->alarms, settings->alarmCount, alarmsVersion);
  sendJson(out);
}

static void handleReminders() {
  if (!onHomeNetwork()) return;
  JsonOut out(reply, sizeof(reply));
  writeRemindersJson(out, settings->reminders, settings->reminderCount, remindersVersion);
  sendJson(out);
}

static void handleAlarmsChange() {
  FormField fields[FORM_FIELDS_MAX];
  int count = readSignedInForm(fields);
  if (count < 0) return;
  if (!formVersionMatches(fields, (uint8_t)count, alarmsVersion)) {
    sendText(409, F("Another page changed this list. Check it and try again."));
    return;
  }
  AlarmSetting list[SETTINGS_MAX_ALARMS];
  uint8_t size = 0;
  FlashText error = nullptr;
  if (!applyAlarmsForm(fields, (uint8_t)count, list, &size, &error)) {
    sendText(400, error);
    return;
  }
  clockSetAlarms(list, size);
  alarmsVersion++;
  sendText(200, F("Saved."));
}

static void handleRemindersChange() {
  FormField fields[FORM_FIELDS_MAX];
  int count = readSignedInForm(fields);
  if (count < 0) return;
  if (!formVersionMatches(fields, (uint8_t)count, remindersVersion)) {
    sendText(409, F("Another page changed this list. Check it and try again."));
    return;
  }
  Reminder list[MAX_REMINDERS];
  uint8_t size = 0;
  FlashText error = nullptr;
  if (!applyRemindersForm(fields, (uint8_t)count, list, &size, &error)) {
    sendText(400, error);
    return;
  }
  clockSetReminders(list, size);
  remindersVersion++;
  sendText(200, F("Saved."));
}

static void handleMessage() {
  if (!onHomeNetwork() || !requirePin()) return;
  char text[REMINDER_TEXT_SIZE];
  uint8_t minutes = 0;
  FlashText error = nullptr;
  if (!messageForm(server->arg(F("text")).c_str(), server->arg(F("minutes")).c_str(), text, &minutes, &error)) {
    sendText(400, error);
    return;
  }
  clockShowMessage(text, minutes);
  sendText(200, F("Showing."));
}

static void handleMessageStop() {
  if (!onHomeNetwork() || !requirePin()) return;
  clockStopMessage();
  sendText(200, F("Stopped."));
}

static void handleTime() {
  if (!onHomeNetwork() || !requirePin()) return;
  uint32_t utc = 0;
  uint16_t ms = 0;
  FlashText error = nullptr;
  if (!parsePhoneTime(server->arg(F("t")).c_str(), &utc, &ms, &error)) {
    sendText(400, error);
    return;
  }
  clockSetPhoneTime(utc, millis() - ms);
  sendText(200, F("Time set."));
}

static void handleScan() {
  if (!onHomeNetwork() || !requirePin()) return;
  netStartScan();
  sendText(200, F("Scanning."));
}

static void handleWifiChange() {
  if (!onHomeNetwork() || !requirePin()) return;
  char name[WIFI_NAME_SIZE];
  char pass[WIFI_PASSWORD_SIZE];
  FlashText error = nullptr;
  String ssid = server->arg(F("ssid"));
  String password = server->arg(F("pass"));
  bool typed = server->hasArg(F("pass"));
  if (!wifiFormLogin(ssid.c_str(), typed ? password.c_str() : nullptr, *settings, name, pass, &error)) {
    sendText(400, error);
    return;
  }
  netSetLogin(name, pass);  // already checked
  memset(pass, 0, sizeof(pass));
  clockSaveLater();
  char text[WIFI_NAME_SIZE + 40];
  snprintf_P(text, sizeof(text), PSTR("Saved. The clock now joins %s."), name);
  sendText(200, text);
  netLoginChanged(false);  // after the reply has gone out
}

static void handleReboot() {
  if (!onHomeNetwork() || !requirePin()) return;
  if (fwOnTrial()) {
    // The bootloader takes any restart before the new firmware is kept as a failure
    sendText(409, F("The new firmware is on trial, and a restart now brings the old one back. "
                    "Wait until it is kept, 10 seconds after it joins the Wi-Fi."));
    return;
  }
  sendText(200, F("Restarting."));
  restartDue = true;
  restartAtMs = millis();
}

/** New pins are read only at the start, so a saved set restarts the clock. */
static void handlePinsChange() {
  FormField fields[FORM_FIELDS_MAX];
  int count = readSignedInForm(fields);
  if (count < 0) return;
  if (fwOnTrial()) {
    sendText(409, F("The new firmware is on trial, and the restart for new pins brings the old one back. "
                    "Wait until it is kept, 10 seconds after it joins the Wi-Fi."));
    return;
  }
  int8_t saved[PIN_ROLES];
  char error[80];
  if (!applyPinsForm(fields, (uint8_t)count, PIN_CHIP, pinsNow(), BOARD_PINS, saved, error, sizeof(error))) {
    sendText(400, error);
    return;
  }
  clockSetPins(saved);
  clockSaveLater();  // webLoop() saves it before the restart
  sendText(200, F("Saved. The clock restarts with the new pins."));
  restartDue = true;
  restartAtMs = millis();
}

// ----------------------------------------------------------------------------
// A new firmware: POST /api/firmware (Firmware.h). The ESP32 boards take the file
// as the plain body: the server hands it over in pieces of 1436 bytes, and refuses
// multipart (tools/patch_webserver.py). The D1 mini server has no such way, so its
// page sends a form, and the server hands over the file part in pieces of 2048 bytes.
// The steps of the request are in lib/WifiLogic/FirmwareUpload.h.
// ----------------------------------------------------------------------------

/** The board side of an upload: the firmware writer and this request */
class BoardUpload : public UploadBoard {
 public:
  uint16_t start(long length) override {
#if defined(ARDUINO_ARCH_ESP8266)
    webRequestAllowUpload();
#endif
    return fwStart(length);
  }
  uint16_t write(const uint8_t* data, size_t size) override { return fwWrite(data, size); }
  uint16_t finish() override { return fwFinish(); }
  void abort() override { fwAbort(); }
  const char* error() override { return fwError(); }
  void answer(uint16_t status, const char* text, bool close) override {
    sendText(status, text);
    if (close) server->client().stop();
  }
  void answer(uint16_t status, FlashText text, bool close) override {
    sendText(status, text);
    if (close) server->client().stop();
  }
  void progress(int8_t percent) override { clockFirmwareProgress(percent); }
  void stayAwake(bool on) override { netStayAwake(on); }
  void restartSoon() override {
    restartDue = true;
    restartAtMs = millis();
  }
  bool alarmRings() override { return alarmRinging(); }
  void quiet() override { clockStopSound(); }
};

static BoardUpload uploadBoard;
static UploadFlow upload(uploadBoard, WEB_MAX_UPLOAD_MS);

static void uploadBegin(long length) {
  upload.begin(length, fromOwnPage(), signedIn(), millis());
}

#if defined(ARDUINO_ARCH_ESP8266)

static void handleFirmwarePiece() {
  HTTPUpload& file = server->upload();
  switch (file.status) {
    case UPLOAD_FILE_START:
      uploadBegin(0);
      upload.setLength(file.contentLength);
      break;
    case UPLOAD_FILE_WRITE: upload.piece(file.buf, file.currentSize, file.totalSize + file.currentSize, millis()); break;
    case UPLOAD_FILE_END: upload.end(); break;
    default: upload.brokeOff(); break;
  }
}

#else

static void handleFirmwarePiece() {
  HTTPRaw& raw = server->raw();
  switch (raw.status) {
    case RAW_START: uploadBegin(server->clientContentLength()); break;
    case RAW_WRITE:
      upload.piece(raw.buf, raw.currentSize, raw.totalSize, millis());
      loopAlive();  // a big file on a weak link takes longer than the loop watchdog
      delay(1);  // the idle task runs too, on the boards with one core
      break;
    case RAW_END: upload.end(); break;
    default: upload.brokeOff(); break;
  }
}

#endif

static void handleFirmwareDone() {
  upload.done(fromOwnPage(), signedIn());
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
  if (server->header(F("Sec-WebSocket-Version")) != "13" ||
      !wsHashInput(server->header(F("Sec-WebSocket-Key")).c_str(), input, sizeof(input))) {
    sendText(400, F("A WebSocket key and version 13 are needed."));
    return;
  }
  readPages();  // a page that reloaded may have closed its old socket
  int place = -1;
  for (int i = 0; i < LIVE_PAGES_MAX && place < 0; i++) {
    if (!isOpen(pages[i])) place = i;
  }
  if (place < 0) {
    sendText(503, F("Two pages have the live view already."));
    return;
  }
  uint8_t digest[WS_DIGEST_LENGTH];
  if (mbedtls_sha1(reinterpret_cast<const unsigned char*>(input), strlen(input), digest) != 0) {
    sendText(500, F("The handshake failed."));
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

static void closeLive() {
  for (NetworkClient& page : pages) drop(page);
}

#else

static void liveLoop(uint32_t) {}

static void closeLive() {}

#endif

void webLoop(uint32_t nowMs) {
  pageLoop(nowMs);
  liveLoop(nowMs);
  if (restartDue && nowMs - restartAtMs >= RESTART_DELAY_MS) {
    clockSaveSettingsNow();
    ESP.restart();
  }
}

void webCloseKept() {
  for (PageReply& reply : pageReplies) endPage(reply);
  closeLive();
}

void webBegin(PageServer& pageServer, const Settings* savedSettings) {
  server = &pageServer;
  settings = savedSettings;
  static const char* HEADERS[] = { "Cookie", "If-None-Match", "Origin", "Sec-WebSocket-Key", "Sec-WebSocket-Version" };
  alarmsVersion = hardwareRandom();
  remindersVersion = hardwareRandom();
  server->collectHeaders(HEADERS, sizeof(HEADERS) / sizeof(HEADERS[0]));

  server->on(F("/api/state"), HTTP_GET, handleState);
  server->on(F("/api/settings"), HTTP_GET, handleSettings);
  server->on(F("/api/settings"), HTTP_POST, handleSettingsChange);
  server->on(F("/api/wifi"), HTTP_GET, handleWifi);
  server->on(F("/api/wifi"), HTTP_POST, handleWifiChange);
  server->on(F("/api/wifi/scan"), HTTP_POST, handleScan);
  server->on(F("/api/session"), HTTP_GET, handleSession);
  server->on(F("/api/auth"), HTTP_POST, handleAuth);
  server->on(F("/api/pin"), HTTP_POST, handlePin);
  server->on(F("/api/logout"), HTTP_POST, handleLogout);
  server->on(F("/api/ha"), HTTP_GET, handleHa);
  server->on(F("/api/ha"), HTTP_POST, handleHaChange);
  server->on(F("/api/alarms"), HTTP_GET, handleAlarms);
  server->on(F("/api/alarms"), HTTP_POST, handleAlarmsChange);
  server->on(F("/api/reminders"), HTTP_GET, handleReminders);
  server->on(F("/api/reminders"), HTTP_POST, handleRemindersChange);
  server->on(F("/api/message"), HTTP_POST, handleMessage);
  server->on(F("/api/message/stop"), HTTP_POST, handleMessageStop);
  server->on(F("/api/time"), HTTP_POST, handleTime);
  server->on(F("/api/reboot"), HTTP_POST, handleReboot);
  server->on(F("/api/system"), HTTP_GET, handleSystem);
  server->on(F("/api/pins"), HTTP_GET, handlePins);
  server->on(F("/api/pins"), HTTP_POST, handlePinsChange);
  server->on(F("/api/firmware"), HTTP_POST, handleFirmwareDone, handleFirmwarePiece);
#if defined(ARDUINO_ARCH_ESP32)
  server->on(F("/api/live"), HTTP_GET, handleLive);
#endif
}

#endif
