/**
 * @file HaClient.cpp
 * @brief Home Assistant over MQTT (see HaClient.h)
 *
 * The steps, each run from haUpdate() without waiting:
 *   1. Look up the broker's name with lwIP's own lookup, which answers by callback.
 *      An IP address needs no lookup. The core's hostByName() is not used: it waits,
 *      and on the ESP32 it clears lwIP's name cache without the core lock, which can
 *      crash the board while SNTP looks up its server.
 *   2. Check that the broker's port answers: a raw lwIP TCP connect, closed again at
 *      once. A refused port answers at once; a computer that is off does not answer,
 *      and the check gives up after 5 s with no wait in the loop.
 *   3. The MQTT connect, which now takes one round trip.
 *   4. Online: the discovery messages, one every 50 ms, then the states. A message
 *      goes only when the TCP buffer has room for all of it, so a send never waits.
 * A failure waits 30 s, then longer each time up to 5 minutes (HaRetry).
 *
 * @license MIT
 */

#include "HaClient.h"

#if HAS_WIFI

#include <HomeAssistant.h>
#include <PubSubClient.h>
#include <lwip/dns.h>
#include <lwip/tcp.h>

#if defined(ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#include <lwip/sockets.h>
#include <lwip/tcpip.h>
#endif

#include "ClockApi.h"
#include "WifiNet.h"

// The ESP32 runs lwIP in its own task: calls into it hold the core lock, as AsyncTCP
// does, and the callbacks run in that task under the same lock. The D1 mini has one
// thread: lwIP runs its callbacks only while the loop waits.
#if defined(ESP32)
#if !CONFIG_LWIP_TCPIP_CORE_LOCKING
#error "HaClient.cpp calls lwIP under the core lock, which this core does not have"
#endif
#define CORE_LOCK() LOCK_TCPIP_CORE()
#define CORE_UNLOCK() UNLOCK_TCPIP_CORE()
// lwIP calls a socket writable only while more than TCP_SNDLOWAT bytes are free
static_assert(HA_BUFFER_SIZE < TCP_SNDLOWAT, "a writable socket must take a whole message");
#else
#define CORE_LOCK()
#define CORE_UNLOCK()
static_assert(HA_BUFFER_SIZE <= TCP_SND_BUF, "the TCP buffer must take a whole message");
#endif

namespace {

const uint32_t LOOKUP_LIMIT_MS = 20 * 1000UL;  // lwIP gives up before this; a backstop
const uint32_t CHECK_LIMIT_MS = 5 * 1000UL;    // a broker on the home network answers well within this
const uint16_t WAIT_CAP_MS = 1000;             // the MQTT client's own waits, a backstop
const uint8_t SOCKET_TIMEOUT_S = 1;
const uint16_t KEEP_ALIVE_S = 30;
const uint32_t STUCK_LIMIT_MS = 10 * 1000UL;  // a broker on the home network takes our data within ms
const uint32_t SEND_GAP_MS = 50;  // between discovery messages, so the TCP buffer keeps up
const uint32_t STATES_EVERY_MS = 500;
const uint32_t SATS_EVERY_MS = 60 * 1000UL;  // the count moves often; Home Assistant needs no more
const uint32_t BIRTH_DELAY_MAX_MS = 3000;    // Home Assistant asks for a small random delay

enum Step : uint8_t { STEP_IDLE, STEP_LOOKUP, STEP_CHECK, STEP_ONLINE };
enum Result : uint8_t { RESULT_BUSY, RESULT_OK, RESULT_FAILED, RESULT_REFUSED };

const Settings* settings = nullptr;
char id[HA_ID_SIZE] = "";
char clientId[24];
char statusTopic[HA_TOPIC_SIZE];
char address[IP_TEXT_SIZE];
WiFiClient* tcp = nullptr;  // made the first time Home Assistant is on, never freed
PubSubClient* mqtt = nullptr;
HaRetry retry;
Step step = STEP_IDLE;
bool wifiOnline = false;
const char* error = "";
uint32_t stepMs = 0;
uint32_t brokerIp = 0;  // network order, as lwIP keeps it

// Written by lwIP's callbacks. Each writes its value, then the result.
volatile uint8_t lookupResult = RESULT_BUSY;
volatile uint32_t lookupIp = 0;
volatile uintptr_t lookupRound = 0;  // a late answer to an older lookup is ignored
volatile uint8_t checkResult = RESULT_BUSY;
struct tcp_pcb* checkPcb = nullptr;  // only touched under the core lock

uint8_t discoveryNext = HA_ENTITIES;  // HA_ENTITIES: all sent
uint32_t discoveryAtMs = 0;
uint32_t lastSendMs = 0;
bool statesSent = false;  // all states went out since the last discovery
HaStates sent;
uint32_t statesMs = 0;
uint32_t satsMs = 0;
uint32_t roomMs = 0;  // when the TCP buffer last had room

// ---------------------------------------------------------------------------
// 1. The name lookup

void lookupFound(const char*, const ip_addr_t* found, void* round) {
  if (reinterpret_cast<uintptr_t>(round) != lookupRound) return;
  if (found && IP_IS_V4(found)) {
    lookupIp = ip4_addr_get_u32(ip_2_ip4(found));
    __sync_synchronize();
    lookupResult = RESULT_OK;
  } else {
    lookupResult = RESULT_FAILED;
  }
}

void startLookup(uint32_t nowMs) {
  lookupRound = lookupRound + 1;
  lookupResult = RESULT_BUSY;
  ip_addr_t found;
  void* round = reinterpret_cast<void*>(lookupRound);
  CORE_LOCK();
#if LWIP_IPV4 && LWIP_IPV6
  err_t err = dns_gethostbyname_addrtype(settings->haHost, &found, lookupFound, round, LWIP_DNS_ADDRTYPE_IPV4);
#else
  err_t err = dns_gethostbyname(settings->haHost, &found, lookupFound, round);
#endif
  CORE_UNLOCK();
  if (err == ERR_OK) {  // an IP address, or a name lwIP knows already
    lookupIp = ip4_addr_get_u32(ip_2_ip4(&found));
    lookupResult = RESULT_OK;
  } else if (err != ERR_INPROGRESS) {
    lookupResult = RESULT_FAILED;
  }
  step = STEP_LOOKUP;
  stepMs = nowMs;
}

// ---------------------------------------------------------------------------
// 2. The port check

err_t checkConnected(void*, struct tcp_pcb* pcb, err_t) {
  checkPcb = nullptr;
  tcp_err(pcb, nullptr);
  checkResult = RESULT_OK;
  if (tcp_close(pcb) != ERR_OK) {
    tcp_abort(pcb);
    return ERR_ABRT;
  }
  return ERR_OK;
}

// lwIP has freed the pcb: the port refused (ERR_RST), or lwIP gave up
void checkFailed(void*, err_t err) {
  checkPcb = nullptr;
  checkResult = err == ERR_RST ? RESULT_REFUSED : RESULT_FAILED;
}

void stopCheck() {
  CORE_LOCK();
  if (checkPcb) {
    tcp_err(checkPcb, nullptr);
    tcp_abort(checkPcb);
    checkPcb = nullptr;
  }
  CORE_UNLOCK();
}

void startCheck(uint32_t nowMs) {
  checkResult = RESULT_BUSY;
  ip_addr_t broker;
  const uint8_t* b = reinterpret_cast<const uint8_t*>(&brokerIp);
  IP_ADDR4(&broker, b[0], b[1], b[2], b[3]);
  CORE_LOCK();
  struct tcp_pcb* pcb = tcp_new();
  if (pcb) {
    tcp_err(pcb, checkFailed);
    if (tcp_connect(pcb, &broker, settings->haPort, checkConnected) == ERR_OK) {
      checkPcb = pcb;
    } else {
      tcp_err(pcb, nullptr);
      tcp_close(pcb);  // never connected: freed at once
      checkResult = RESULT_FAILED;
    }
  } else {
    checkResult = RESULT_FAILED;
  }
  CORE_UNLOCK();
  step = STEP_CHECK;
  stepMs = nowMs;
}

// ---------------------------------------------------------------------------
// 3. The MQTT connect, and messages from the broker

void onMessage(char* topic, uint8_t* payload, unsigned int length) {
  HaCommand command = haCommand(topic, payload, length, id);
  if (command.kind == HA_COMMAND_BIRTH) {
    discoveryNext = 0;
    discoveryAtMs = millis() + random(BIRTH_DELAY_MAX_MS);
    debugLine(F("HOME ASSISTANT IS BACK"));
  } else if (command.kind != HA_COMMAND_NONE) {
    clockHaCommand(command);
    statesMs = millis() - STATES_EVERY_MS;  // the new state goes out at once
  }
}

const char* connectError(int state) {
  switch (state) {
    case MQTT_CONNECT_BAD_CREDENTIALS:
    case MQTT_CONNECT_UNAUTHORIZED:
      return "The broker refused the user or password.";
    case MQTT_CONNECTION_TIMEOUT:
      return "The broker took the connection but did not answer MQTT.";
    default:
      return "The broker did not take the MQTT connection.";
  }
}

bool connectMqtt() {
  if (!mqtt) {
    tcp = new WiFiClient();
    mqtt = new PubSubClient(*tcp);
    mqtt->setBufferSize(HA_BUFFER_SIZE);
    mqtt->setCallback(onMessage);
    mqtt->setKeepAlive(KEEP_ALIVE_S);
    mqtt->setSocketTimeout(SOCKET_TIMEOUT_S);
#if defined(ESP8266)
    tcp->setTimeout(WAIT_CAP_MS);  // caps the connect and each write
#else
    tcp->setConnectionTimeout(WAIT_CAP_MS);
#endif
  }
  mqtt->setServer(IPAddress(brokerIp), settings->haPort);
  const char* user = settings->haUser[0] ? settings->haUser : nullptr;
  const char* password = settings->haPassword[0] ? settings->haPassword : nullptr;
  return mqtt->connect(clientId, user, password, statusTopic, 0, true, "offline");
}

// Whether the TCP buffer takes a whole message now. A broker that stops answering
// fills the buffer, and a send then waits for room: 1 s on the D1 mini, up to 10 s
// in the ESP32 core. So nothing is sent until there is room.
bool roomToSend() {
#if defined(ESP8266)
  return tcp->availableForWrite() >= static_cast<int>(HA_BUFFER_SIZE);
#else
  const int socket = tcp->fd();
  if (socket < 0) return false;
  fd_set writable;
  FD_ZERO(&writable);
  FD_SET(socket, &writable);
  struct timeval now = { 0, 0 };
  return select(socket + 1, nullptr, &writable, nullptr, &now) > 0;
#endif
}

// A send that fails all the same drops the connection; the next loop() reports it
void send(const char* topic, const char* payload, bool retained) {
  if (!mqtt->publish(topic, payload, retained)) tcp->stop();
}

void fail(uint32_t nowMs, const char* why) {
  stopCheck();
  if (tcp) tcp->stop();
  retry.failed(nowMs);
  error = why;
  step = STEP_IDLE;
  debugLine(F("HOME ASSISTANT: NO BROKER"));
}

void wentOnline(uint32_t nowMs) {
  send(statusTopic, "online", true);  // the buffer is empty after the connect
  char topic[HA_TOPIC_SIZE];
  haCommandFilter(id, topic, sizeof(topic));
  mqtt->subscribe(topic);
  mqtt->subscribe(HA_BIRTH_TOPIC);
  netIpText(WiFi.localIP(), address);
  discoveryNext = 0;
  discoveryAtMs = nowMs;
  roomMs = nowMs;
  retry.succeeded();
  error = "";
  step = STEP_ONLINE;
  debugLine(F("HOME ASSISTANT ONLINE"));
}

// Drops the connection. Turned off on purpose: "offline" first, when there is room.
// There is no MQTT disconnect, which would wait for room; with none the broker also
// sends the last will, the same retained "offline".
void stop(bool sayOffline) {
  stopCheck();
  lookupRound = lookupRound + 1;
  if (mqtt && mqtt->connected()) {
    if (sayOffline && roomToSend()) mqtt->publish(statusTopic, "offline", true);
    tcp->stop();
  }
  step = STEP_IDLE;
}

// ---------------------------------------------------------------------------
// 4. Discovery and the states

// Retained: Home Assistant subscribes a little after it reads the discovery, and a
// state sent before that would be lost. The broker gives it the last one.
void publishState(HaEntity entity, const char* value) {
  char topic[HA_TOPIC_SIZE];
  if (haStateTopic(entity, id, topic, sizeof(topic))) send(topic, value, true);
}

void publishNumber(HaEntity entity, unsigned value) {
  char text[6];
  snprintf(text, sizeof(text), "%u", value);
  publishState(entity, text);
}

void sendStates(uint32_t nowMs) {
  HaStates now;
  clockHaStates(&now);
  bool all = !statesSent;
  if (all || now.day != sent.day) publishNumber(HA_DAY, now.day);
  if (all || now.night != sent.night) publishNumber(HA_NIGHT, now.night);
  if (all || now.mode != sent.mode) publishState(HA_MODE, haModeName(now.mode));
  if (all || now.chime != sent.chime) publishState(HA_CHIME, now.chime ? "ON" : "OFF");
  if (all || now.ringing != sent.ringing) publishState(HA_RINGING, now.ringing ? "ON" : "OFF");
  if (all || now.source != sent.source) publishState(HA_SOURCE, haSourceName(now.source));
  if (all || strcmp(now.text, sent.text) != 0) publishState(HA_TEXT, now.text);
  if (all || (now.sats != sent.sats && nowMs - satsMs >= SATS_EVERY_MS)) {
    publishNumber(HA_SATS, now.sats);
    satsMs = nowMs;
  } else {
    now.sats = sent.sats;  // not sent yet
  }
  sent = now;
  statesSent = true;
}

void sendNext(uint32_t nowMs) {
  if (discoveryNext < HA_ENTITIES) {
    if (static_cast<int32_t>(nowMs - discoveryAtMs) < 0 || nowMs - lastSendMs < SEND_GAP_MS) return;
    if (!roomToSend()) return;
    HaEntity entity = static_cast<HaEntity>(discoveryNext++);
    char topic[HA_TOPIC_SIZE];
    char payload[HA_BUFFER_SIZE];
    static_assert(sizeof(FIRMWARE_NAME) <= HA_NAME_SIZE, "the name in platformio.ini is too long for the discovery messages");
    HaDevice device = { id, FIRMWARE_VERSION, FIRMWARE_BOARD, address, FIRMWARE_NAME };
    if (haDiscoveryTopic(entity, id, topic, sizeof(topic)) && haDiscoveryPayload(entity, device, payload, sizeof(payload))) {
      send(topic, payload, false);
    }
    lastSendMs = nowMs;
    if (discoveryNext == HA_ENTITIES) statesSent = false;  // the states follow the discovery
    return;
  }
  // All the states together are under 300 bytes, so one check covers them
  if ((!statesSent || nowMs - statesMs >= STATES_EVERY_MS) && roomToSend()) {
    statesMs = nowMs;
    sendStates(nowMs);
  }
}

}  // namespace

// ---------------------------------------------------------------------------

void haBegin(const Settings* clockSettings, const char* hostName) {
  settings = clockSettings;
  const char* dash = strrchr(hostName, '-');  // "gps-clock-1a2b"
  snprintf(id, sizeof(id), "%s", dash ? dash + 1 : hostName);
  snprintf(clientId, sizeof(clientId), "gps_clock_%s", id);
  haStatusTopic(id, statusTopic, sizeof(statusTopic));
}

void haUpdate(uint32_t nowMs, bool online) {
  wifiOnline = online;
  if (!settings || !settings->haOn || !online) {
    if (step != STEP_IDLE) stop(online);
    return;
  }
  switch (step) {
    case STEP_IDLE:
      if (retry.due(nowMs)) startLookup(nowMs);
      break;
    case STEP_LOOKUP:
      if (lookupResult == RESULT_OK) {
        __sync_synchronize();
        brokerIp = lookupIp;
        startCheck(nowMs);
      } else if (lookupResult == RESULT_FAILED || nowMs - stepMs >= LOOKUP_LIMIT_MS) {
        fail(nowMs, "The broker's name was not found. Try its IP address.");
      }
      break;
    case STEP_CHECK:
      if (checkResult == RESULT_OK) {
        if (connectMqtt()) {
          wentOnline(nowMs);
        } else {
          fail(nowMs, connectError(mqtt->state()));
        }
      } else if (checkResult == RESULT_REFUSED) {
        fail(nowMs, "Nothing listens on the broker's port.");
      } else if (checkResult == RESULT_FAILED || nowMs - stepMs >= CHECK_LIMIT_MS) {
        fail(nowMs, "The broker did not answer.");
      }
      break;
    case STEP_ONLINE:
      // With no room even PubSubClient's 2-byte ping in loop() would wait (up to 10 s
      // in the ESP32 core), so nothing runs until there is room again
      if (mqtt->connected() && !roomToSend()) {
        if (nowMs - roomMs >= STUCK_LIMIT_MS) fail(nowMs, "The connection to the broker dropped.");
        break;
      }
      roomMs = nowMs;
      if (!mqtt->loop()) {  // loop() also sees a dropped connection
        fail(nowMs, "The connection to the broker dropped.");
        break;
      }
      sendNext(nowMs);
      break;
  }
}

void haSettingsSaved(bool changed) {
  if (!changed && step == STEP_ONLINE) return;  // nothing new, and the link works
  if (step != STEP_IDLE) stop(true);
  retry.succeeded();  // try at once
  error = "";
}

void haFillView(HaView* view) {
  view->settings = settings;
  view->id = id;
  view->error = error;
  view->retrySeconds = 0;
  uint32_t now = millis();
  if (!settings->haOn) {
    view->state = HA_STATE_OFF;
  } else if (!wifiOnline) {
    view->state = HA_STATE_NO_WIFI;
  } else if (step == STEP_ONLINE) {
    view->state = HA_STATE_ONLINE;
  } else if (step == STEP_IDLE && !retry.due(now)) {
    view->state = HA_STATE_WAITING;
    view->retrySeconds = retry.secondsLeft(now);
  } else {
    view->state = HA_STATE_CONNECTING;
  }
}

#endif
