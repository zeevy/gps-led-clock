/**
 * @file WifiNet.cpp
 * @brief Wi-Fi, the setup hotspot and its page, mDNS and NTP (see WifiNet.h)
 *
 * The setup page runs only while the hotspot is open. The hotspot has a WPA2 password
 * that only the matrix shows, so only someone at the clock can reach the page.
 * On the home network the same server on port 80 serves the web UI instead (WebUi.cpp).
 * The saved password is never sent to a page or printed.
 *
 * @license MIT
 */

#include "WifiNet.h"

#if HAS_WIFI

#include <DNSServer.h>
#include <sys/time.h>
#include <time.h>

#if defined(ARDUINO_ARCH_ESP8266)
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <coredecls.h>
#include <lwip/apps/sntp.h>
#else
#include <WiFi.h>
#include <ESPmDNS.h>
#include <esp_mac.h>
#include <esp_sntp.h>
#endif

#include <AccessPin.h>
#include <ClockLogic.h>
#include <TimeZone.h>
#include <WifiJoin.h>

#include "ClockApi.h"
#include "config.h"
#include "Firmware.h"
#include "WebUi.h"

static const uint32_t NET_STEP_MS = 100;                  // the Wi-Fi rules run this often
static const uint32_t REPLY_GAP_MS = 1000;                // the setup page's reply gets out before the radio switches
static const uint32_t HOTSPOT_SCROLL_MS = 60 * 1000UL;    // with no network saved, the hotspot scrolls this often
static const uint32_t SYSTEM_CLOCK_SET_MS = 60 * 1000UL;  // the GPS sets the system clock this often
static const uint32_t SECONDS_1970_TO_2000 = 946684800UL;

static Settings* settings = nullptr;

static WifiJoin join;
static PowerSaver saver(false);  // netBegin() sets it from the settings
static DNSServer dns;
static PageServer server(80);
static bool serverOn = false;

static char hotspotName[24];      // "gps-clock-setup-1A2B"
static char hostName[16];         // "gps-clock-1a2b"
static char hotspotPassword[10];  // 8 digits, made the first time the hotspot opens
static bool portalOn = false;     // the hotspot, its DNS and the setup page run
static bool mdnsOn = false;
static bool sntpOn = false;
static IPAddress shownAddress;    // the address last scrolled after joining

static char scrollText[72];
static bool scrollDue = false;
static uint32_t lastHotspotScrollMs = 0;
static bool showPin = false;      // the next "WIFI OK" scroll also shows the PIN: after a setup or a new PIN

static bool newLoginDue = false;  // the setup page or the web UI saved a network: try it after REPLY_GAP_MS
static uint32_t newLoginMs = 0;

static volatile bool ntpTimeSet = false;   // NTP set the system clock: for netTakeNtpTime()
static volatile bool ntpTimeSeen = false;  // the same, for the power saver
static bool systemClockSet = false;
static uint32_t systemClockSetMs = 0;

static bool hasLogin() {
  return settings->wifiName[0] != '\0';
}

// ----------------------------------------------------------------------------
// NTP
// ----------------------------------------------------------------------------

#if defined(ARDUINO_ARCH_ESP8266)
// The core asks this function how long to wait between NTP requests.
extern "C" uint32_t sntp_update_delay_MS_rfc_not_less_than_15000() {
  return NTP_WAKE_EVERY_MS;
}
#else
// Runs in the network task: only set flags here.
static void ntpSynced(struct timeval*) {
  ntpTimeSet = true;
  ntpTimeSeen = true;
}
#endif

// Both calls also set the zone rule (the TZ variable), so they get the saved one
static void startNtp() {
#if defined(ARDUINO_ARCH_ESP8266)
  configTime(settings->zoneRule, NTP_SERVER_1, NTP_SERVER_2);
#else
  sntp_set_sync_interval(NTP_WAKE_EVERY_MS);
  configTzTime(settings->zoneRule, NTP_SERVER_1, NTP_SERVER_2);
#endif
  sntpOn = true;
}

static void stopNtp() {
  if (!sntpOn) return;
#if defined(ARDUINO_ARCH_ESP8266)
  sntp_stop();
#else
  esp_sntp_stop();
#endif
  sntpOn = false;
}

void netSyncNow() {
  if (sntpOn) startNtp();  // a start asks at once
}

bool netTakeNtpTime(uint32_t* utcSeconds, uint32_t* secondStartMs) {
  if (!ntpTimeSet) return false;
  ntpTimeSet = false;
  struct timeval now;
  gettimeofday(&now, nullptr);
  uint32_t nowMs = millis();
  if (now.tv_sec < (time_t)SECONDS_1970_TO_2000) return false;
  *utcSeconds = (uint32_t)(now.tv_sec - SECONDS_1970_TO_2000);
  *secondStartMs = nowMs - (uint32_t)(now.tv_usec / 1000);
  return true;
}

void netGpsTime(uint32_t utcSeconds, uint32_t nowMs) {
  if (systemClockSet && nowMs - systemClockSetMs < SYSTEM_CLOCK_SET_MS) return;
  systemClockSet = true;
  systemClockSetMs = nowMs;
  struct timeval tv = { (time_t)(utcSeconds + SECONDS_1970_TO_2000), 0 };
  settimeofday(&tv, nullptr);
}

// ----------------------------------------------------------------------------
// The setup page
// ----------------------------------------------------------------------------

static const char PAGE_TOP[] PROGMEM =
  "<!DOCTYPE html><html><head><meta charset=utf-8>"
  "<meta name=viewport content='width=device-width,initial-scale=1'>"
  "<title>GPS clock setup</title><style>"
  "body{font-family:sans-serif;margin:24px auto;max-width:400px;padding:0 16px}"
  "label{display:block;margin-top:16px}"
  "input,select,button{font-size:16px;width:100%;padding:8px;margin-top:4px;box-sizing:border-box}"
  "button{margin-top:24px}</style></head><body>";

static const char PAGE_BOTTOM[] PROGMEM = "</body></html>";

/** Sends a short page with one message and a link back to the form. */
static void sendMessagePage(int code, const char* message, const char* name) {
  char escaped[WIFI_NAME_SIZE * 6];
  htmlEscape(escaped, sizeof(escaped), name);
  char body[448];  // the longest, the "Saved" page with a name of 32 quote marks, is 384
  snprintf_P(body, sizeof(body), message, escaped);
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(code, "text/html", "");
  server.sendContent_P(PAGE_TOP);
  server.sendContent(body, strlen(body));
  server.sendContent_P(PAGE_BOTTOM);
  server.sendContent("", 0);
}

static void sendSetupPage() {
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");
  server.sendContent_P(PAGE_TOP);
  static const char FORM_TOP[] PROGMEM =
    "<h2>GPS clock setup</h2><form method=post action=/save>"
    "<label>Wi-Fi network<select name=n><option value=''>Pick one</option>";
  server.sendContent_P(FORM_TOP);

  // The networks the hotspot found when it opened, each name once
  char escaped[WIFI_NAME_SIZE * 6];
  char line[WIFI_NAME_SIZE * 12 + 48];
  int count = WiFi.scanComplete();
  for (int i = 0; i < count; i++) {
    String name = WiFi.SSID(i);
    if (name.length() == 0) continue;
    bool seen = false;
    for (int j = 0; j < i && !seen; j++) seen = WiFi.SSID(j) == name;
    if (seen) continue;
    htmlEscape(escaped, sizeof(escaped), name.c_str());
    bool saved = strcmp(name.c_str(), settings->wifiName) == 0;
    snprintf(line, sizeof(line), "<option value=\"%s\"%s>%s</option>", escaped, saved ? " selected" : "", escaped);
    server.sendContent(line, strlen(line));
  }

  bool format24 = clockIs24Hour();
  snprintf_P(line, sizeof(line),
             PSTR("</select></label><label>Or type its name<input name=m maxlength=32></label>"
                  "<label>Password<input name=p type=password maxlength=64 autocomplete=off></label>"
                  "<label>Time format<select name=f><option value=12%s>12 hour</option>"
                  "<option value=24%s>24 hour</option></select></label>"),
             format24 ? "" : " selected", format24 ? " selected" : "");
  server.sendContent(line, strlen(line));
  static const char FORM_BOTTOM[] PROGMEM =
    "<button>Save</button></form>"
    "<p>The clock joins the network and closes this hotspot. Then this phone goes back to its own Wi-Fi.</p>";
  server.sendContent_P(FORM_BOTTOM);
  server.sendContent_P(PAGE_BOTTOM);
  server.sendContent("", 0);
}

static void saveSetup() {
  String typed = server.arg("m");
  String picked = server.arg("n");
  String password = server.arg("p");
  const char* name = typed.length() > 0 ? typed.c_str() : picked.c_str();
  if (!validWifiLogin(name, password.c_str())) {
    sendMessagePage(400, PSTR("<h2>Not saved</h2><p>Check the network \"%s\". The name needs 1 to 32 characters. "
                              "The password needs 8 to 63 characters, or none for an open network.</p>"
                              "<p><a href=/>Back</a></p>"), name);
    return;
  }
  memset(settings->wifiName, 0, WIFI_NAME_SIZE);
  memset(settings->wifiPassword, 0, WIFI_PASSWORD_SIZE);
  strlcpy(settings->wifiName, name, WIFI_NAME_SIZE);
  strlcpy(settings->wifiPassword, password.c_str(), WIFI_PASSWORD_SIZE);
  showPin = true;  // the first join after a setup shows the web PIN
  clockSettingsChanged(0, server.arg("f") == "24");
  sendMessagePage(200, PSTR("<h2>Saved</h2><p>The clock now joins \"%s\" and closes this hotspot. "
                            "When it joins, the matrix scrolls its address.</p>"
                            "<p>If the password is wrong, the hotspot opens again in about 20 seconds.</p>"), name);
  newLoginDue = true;
  newLoginMs = millis();
}

// Phones check for internet with a known address. The answer sends them to the setup
// page, so the phone opens it by itself.
static void sendToSetupPage() {
  IPAddress address = WiFi.softAPIP();
  char location[32];
  snprintf_P(location, sizeof(location), PSTR("http://%u.%u.%u.%u/"), address[0], address[1], address[2], address[3]);
  server.sendHeader("Location", location, true);
  server.send(302, "text/plain", "");
}

void netHotspotText(char* text, size_t size) {
  snprintf_P(text, size, PSTR("WIFI SETUP %s PASSWORD %s"), hotspotName, hotspotPassword);
}

static void sendRoot() {
  if (portalOn) sendSetupPage();
  else webSendPage();
}

static void sendSave() {
  if (portalOn) saveSetup();
  else server.send(404, "text/plain", "Not found\n");
}

static void sendNotFound() {
  if (portalOn) sendToSetupPage();
  else server.send(404, "text/plain", "Not found\n");
}

// ----------------------------------------------------------------------------
// The radio
// ----------------------------------------------------------------------------

static void startServer() {
  if (serverOn) return;
  server.begin();
  serverOn = true;
}

static void stopServer() {
  if (!serverOn) return;
  webCloseLive();
  server.stop();
  serverOn = false;
}

/** Makes the first web PIN. With the radio on, which feeds the random number generator. */
static void makePin() {
  if (settings->webPin != NO_PIN) return;
  settings->webPin = accessPinFromRandom(hardwareRandom());
  showPin = true;
  clockSettingsChanged(0, clockIs24Hour());
}

static void closePortal() {
  if (!portalOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  portalOn = false;
}

static void stopMdns() {
  if (!mdnsOn) return;
  MDNS.end();
  mdnsOn = false;
}

static void startJoin() {
  stopServer();
  closePortal();
  WiFi.setHostname(hostName);  // before the mode, which gives the station its name
  if (WiFi.getMode() == WIFI_STA) WiFi.disconnect();  // a new try from the start
  else WiFi.mode(WIFI_STA);
  WiFi.begin(settings->wifiName, settings->wifiPassword);
}

static void openPortal(uint32_t nowMs) {
  stopMdns();
  WiFi.setHostname(hostName);
  WiFi.mode(WIFI_AP_STA);  // the station side looks for networks for the page
  WiFi.disconnect();       // stop joining
  if (hotspotPassword[0] == '\0') {
    // Made with the radio on, which feeds the hardware random number generator
    formatHotspotPassword(hotspotPassword, sizeof(hotspotPassword), hardwareRandom());
  }
  WiFi.softAP(hotspotName, hotspotPassword);  // at 192.168.4.1, the default of both cores
  WiFi.scanDelete();
  WiFi.scanNetworks(true);  // in the background: the page lists what it found
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());  // every name leads to the clock
  stopServer();  // a 10 second hold opens the hotspot while the web UI runs
  startServer();
  portalOn = true;
  makePin();

  netHotspotText(scrollText, sizeof(scrollText));
  scrollDue = true;
  lastHotspotScrollMs = nowMs;
}

static void cameOnline() {
  stopMdns();
  mdnsOn = MDNS.begin(hostName);
  startServer();
  makePin();
  IPAddress address = WiFi.localIP();
  if (!(address == shownAddress) || showPin) {
    shownAddress = address;
    int length = snprintf_P(scrollText, sizeof(scrollText), PSTR("WIFI OK %u.%u.%u.%u"),
                            address[0], address[1], address[2], address[3]);
    if (showPin && length > 0 && (size_t)length < sizeof(scrollText)) {
      char pin[ACCESS_PIN_DIGITS + 1];
      accessPinFormat(settings->webPin, pin);
      snprintf_P(scrollText + length, sizeof(scrollText) - length, PSTR(" PIN %s"), pin);
    }
    showPin = false;
    scrollDue = true;
  }
}

static void turnOff() {
  stopServer();
  closePortal();
  stopMdns();
  stopNtp();
  WiFi.mode(WIFI_OFF);
}

/** One pass of the Wi-Fi rules, and the WiFi calls for what they ask. */
static void step(uint32_t nowMs, bool gpsTime) {
  if (newLoginDue && nowMs - newLoginMs >= REPLY_GAP_MS) {
    newLoginDue = false;
    join.loginChanged();
  }

  WifiInput in;
  in.nowMs = nowMs;
  in.hasLogin = hasLogin();
  in.connected = WiFi.status() == WL_CONNECTED;
  in.hotspotPhones = portalOn ? WiFi.softAPgetStationNum() : 0;
  if (in.hotspotPhones > 0) saver.wake(nowMs);  // someone is setting it up: keep the radio on
  bool ntpSeen = ntpTimeSeen;
  ntpTimeSeen = false;
  in.radioWanted = saver.radioWanted(nowMs, in.hasLogin, gpsTime, ntpSeen);
  if (fwOnTrial()) in.radioWanted = true;  // a new firmware proves itself on the Wi-Fi

  switch (join.update(in)) {
    case WIFI_DO_JOIN:
      startJoin();
      break;
    case WIFI_DO_OPEN_HOTSPOT:
      openPortal(nowMs);
      break;
    case WIFI_DO_CAME_ONLINE:
      cameOnline();
      break;
    case WIFI_DO_TURN_OFF:
      turnOff();
      break;
    default:
      break;
  }

  // NTP runs while online and the GPS gives no time
  bool ntpWanted = join.state() == WIFI_STATE_ONLINE && !gpsTime;
  if (ntpWanted && !sntpOn) startNtp();
  else if (!ntpWanted && sntpOn) stopNtp();

  // While nobody has set the clock up, the hotspot keeps showing how to join it
  if (portalOn && !in.hasLogin && nowMs - lastHotspotScrollMs >= HOTSPOT_SCROLL_MS) {
    netHotspotText(scrollText, sizeof(scrollText));
    scrollDue = true;
    lastHotspotScrollMs = nowMs;
  }
}

void netBegin(Settings* saved) {
  settings = saved;
  saver.setOn(settings->powerSaving != 0);

  uint8_t mac[6];
#if defined(ARDUINO_ARCH_ESP8266)
  WiFi.macAddress(mac);
#else
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
#endif
  formatHotspotName(hotspotName, sizeof(hotspotName), mac);
  formatHostName(hostName, sizeof(hostName), mac);

  setZoneRule(settings->zoneRule);
#if defined(ARDUINO_ARCH_ESP8266)
  settimeofday_cb([](bool fromNtp) {
    if (!fromNtp) return;  // netGpsTime() also sets the clock
    ntpTimeSet = true;
    ntpTimeSeen = true;
  });
#else
  sntp_set_time_sync_notification_cb(ntpSynced);
#endif

  WiFi.persistent(false);  // the settings struct keeps the network, not the Wi-Fi driver
  // One server on port 80: the setup page while the hotspot is open, the web UI on the
  // home network
  server.on("/", HTTP_GET, sendRoot);
  server.on("/save", HTTP_POST, sendSave);
  server.onNotFound(sendNotFound);
  webBegin(server, settings);
#if defined(ARDUINO_ARCH_ESP32)
  server.enableDelay(false);  // else each handleClient() with no request waits 1 ms
#endif
}

void netUpdate(uint32_t nowMs, bool gpsTime) {
  static uint32_t lastStepMs = 0;
  static bool stepped = false;
  if (!stepped || nowMs - lastStepMs >= NET_STEP_MS) {
    stepped = true;
    lastStepMs = nowMs;
    step(nowMs, gpsTime);
  }
  if (portalOn) dns.processNextRequest();
  if (serverOn) server.handleClient();
  // Also with the server off: power saving may turn the radio off while a restart into
  // a new firmware is due. millis(), not nowMs: a request just handled may have set a
  // time after it.
  webLoop(millis());
#if defined(ARDUINO_ARCH_ESP8266)
  if (mdnsOn) MDNS.update();
#endif
}

void netWake(uint32_t nowMs) {
  saver.wake(nowMs);
}

void netOpenHotspot(uint32_t nowMs) {
  saver.wake(nowMs);
  join.openHotspot();
}

bool netTakeScroll(char* text, size_t size) {
  if (!scrollDue) return false;
  scrollDue = false;
  strlcpy(text, scrollText, size);
  return true;
}

void netStatusText(char* text, size_t size) {
  switch (join.state()) {
    case WIFI_STATE_ONLINE: {
      IPAddress address = WiFi.localIP();
      char pin[ACCESS_PIN_DIGITS + 1] = "";
      if (settings->webPin != NO_PIN) accessPinFormat(settings->webPin, pin);
      snprintf_P(text, size, PSTR("%s.local %u.%u.%u.%u PIN %s"), hostName, address[0], address[1], address[2],
                 address[3], pin);
      break;
    }
    case WIFI_STATE_HOTSPOT:
      netHotspotText(text, size);
      break;
    case WIFI_STATE_OFF:
      // The hold just woke the radio: the next step joins
      if (hasLogin()) snprintf_P(text, size, PSTR("WIFI JOINING %s"), settings->wifiName);
      else strlcpy(text, "WIFI OFF", size);
      break;
    default:
      snprintf_P(text, size, PSTR("WIFI JOINING %s"), settings->wifiName);
      break;
  }
}

bool netHotspotOpen() {
  return portalOn;
}

bool netOnline() {
  return join.state() == WIFI_STATE_ONLINE;
}

const char* netHostName() {
  return hostName;
}

void netStayAwake(bool awake) {
#if defined(ARDUINO_ARCH_ESP8266)
  (void)awake;
#else
  WiFi.setSleep(!awake);
#endif
}

const char* netStateName() {
  static const char* const NAMES[] = { "off", "joining", "online", "hotspot", "retrying" };
  return NAMES[join.state()];
}

// ----------------------------------------------------------------------------
// For the web UI
// ----------------------------------------------------------------------------

void netZoneChanged() {
  setZoneRule(settings->zoneRule);
}

void netPowerSaving(bool on, uint32_t nowMs) {
  if (on && !saver.on()) saver.wake(nowMs);  // the page that turned it on keeps the clock for 10 minutes
  saver.setOn(on);
}

void netLoginChanged(bool showPinAtJoin) {
  if (showPinAtJoin) showPin = true;
  newLoginDue = true;
  newLoginMs = millis();
}

bool netLoginPending() {
  return newLoginDue;
}

void netFillState(StateView* view) {
  static char ip[16];
  bool online = join.state() == WIFI_STATE_ONLINE;
  IPAddress address = WiFi.localIP();
  if (online) snprintf_P(ip, sizeof(ip), PSTR("%u.%u.%u.%u"), address[0], address[1], address[2], address[3]);
  else ip[0] = '\0';
  view->wifi = netStateName();
  view->rssi = online ? WiFi.RSSI() : 0;
  view->ip = ip;
  view->host = hostName;
}

static bool scanStarted = false;

void netStartScan() {
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
  scanStarted = true;
}

uint8_t netScanState() {
  int count = WiFi.scanComplete();
  if (count == WIFI_SCAN_RUNNING) return SCAN_BUSY;
  if (count >= 0) return SCAN_DONE;
  return scanStarted ? SCAN_DONE : SCAN_NONE;  // a failed scan shows as done with no networks
}

static int scanRssi(void*, uint8_t index) {
  return WiFi.RSSI(index);
}

static bool scanNamed(void*, uint8_t index) {
  return WiFi.SSID(index).length() > 0;
}

static bool scanSameName(void*, uint8_t a, uint8_t b) {
  return WiFi.SSID(a) == WiFi.SSID(b);
}

NetworkList netScanList() {
  int count = WiFi.scanComplete();
  NetworkList list;
  list.count = count > 0 ? (count > 255 ? 255 : (uint8_t)count) : 0;
  list.rssi = scanRssi;
  list.named = scanNamed;
  list.sameName = scanSameName;
  list.context = nullptr;
  return list;
}

void netScanNetwork(uint8_t index, WifiNetView* net) {
  static char name[WIFI_NAME_SIZE];
  strlcpy(name, WiFi.SSID(index).c_str(), sizeof(name));
  net->ssid = name;
  net->rssi = WiFi.RSSI(index);
#if defined(ARDUINO_ARCH_ESP8266)
  net->lock = WiFi.encryptionType(index) != ENC_TYPE_NONE;
#else
  net->lock = WiFi.encryptionType(index) != WIFI_AUTH_OPEN;
#endif
}

#endif
