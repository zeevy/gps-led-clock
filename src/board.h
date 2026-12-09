/**
 * @file board.h
 * @brief Hardware abstraction layer: pins and board specific calls
 *
 * The app code uses only the pins and functions defined here. Each
 * supported core has one block below. A new board on a supported core
 * needs only a PlatformIO env; a new core needs a new block here.
 * The matrix CS pin, the GPS pins, the button and the buzzer can be changed
 * per env with a build flag, for example -D PIN_GPS_RX=7. The matrix DIN and
 * CLK pins are the board's hardware SPI pins (MOSI and SCK). These are the
 * board's own pins. On the Wi-Fi boards the Hardware screen of the web page
 * can move them, but for DIN, CLK and the light sensor on the D1 mini
 * (lib/WifiLogic/PinRules.h lists the pins it offers). The clock uses the new
 * pins from the next start.
 *
 * The button goes from its pin to GND and uses the internal pull-up. The
 * buzzer is a passive buzzer from 5 V to an NPN transistor, with 1k from the
 * pin to the base, so no pin carries the buzzer current. The light sensor
 * (LDR, only in BRIGHTNESS_LDR mode) goes from the board's supply (5 V on the
 * Nano, 3.3 V on the others) to PIN_LDR, with 10k from PIN_LDR to GND.
 *
 * @license MIT
 */

#ifndef BOARD_H
#define BOARD_H

#include <Arduino.h>
#include <SPI.h>

// GPS serial speed. 9600 is the NEO-6M factory default, and a software
// serial port on a 16 MHz AVR cannot receive 115200 reliably.
#ifndef GPS_BAUD
#define GPS_BAUD 9600
#endif

// HAS_WIFI: 1 on the boards with Wi-Fi (ESP8266 and ESP32), 0 on the Nano.
// STORAGE_SIZE: bytes of EEPROM the clock uses (see Storage.cpp).
//   Nano: the time format at address 0, the 4 byte power cycle count at address 1,
//   the done day of up to 4 alarms from address 16, the cleared day of up to 8
//   reminders from address 24 and the position (2 floats) from address 40.
//   Wi-Fi boards: the time format at address 0 and the settings struct from
//   address 16 (lib/WifiLogic/Settings.h), with room to grow.

// Every core block defines the same calls:
//   gpsSerial()     the GPS port (a Stream)
//   gpsBegin()      starts the GPS port at GPS_BAUD
//   spiBegin()      starts the SPI bus for the matrix, before ledMatrix.begin()
//   storageBegin()  call once before the first EEPROM access
//   storageCommit() call after EEPROM writes, so they reach the flash; false when the write failed
//   seedRandom()    seeds randomBelow() where the core needs it
//   randomBelow(n)  a number from 0 to n - 1, for the start up sparkle
//   buzzerBegin()   sets up the buzzer pin, quiet
//   buzzerTone(hz)  plays a tone until the next call; 0 is quiet
//   ldrBegin()      sets up the light sensor pin
//   ldrRead()       the light sensor reading, 0 to 1023
//   buttonPin()     the button pin
//   matrixCsPin()   the matrix CS pin
// The Wi-Fi boards also define (board_pins.h):
//   PIN_CHIP          the chip, for the pins the Hardware screen offers (PinRules.h)
//   CHIP_NAME         the chip name, for the Improv device info
//   readMac(mac)      the 6 byte Wi-Fi station MAC
//   BOARD_PINS        the board's own pins, in PinRole order
//   pinsNow()         the pins the clock runs with: BOARD_PINS until pinsStart()
//   pinsStart(saved)  takes the pins saved from the Hardware screen. Call it once,
//                     before any pin starts.
//   hardwareRandom()  a random number from the hardware, for the hotspot password,
//                     the web PIN and the web session. Call it with the radio on,
//                     which feeds the random number generator.
//   CPU_TOP_MHZ       the fastest CPU speed the Settings screen offers
//   cpuOwnMhz()       the board's own CPU speed, as it started
//   setCpuSpeed(mhz)  runs the CPU at 80, 160 or 240 MHz
//   uptimeSeconds()   seconds since the start, for the web UI
//   freeHeap()        free heap bytes, for the web UI

#if defined(ARDUINO_ARCH_AVR)

// Arduino Nano (ATmega328P). The matrix is on hardware SPI:
// DIN = D11 (MOSI), CLK = D13 (SCK).

#include <NeoSWSerial.h>

#define HAS_WIFI 0
#define STORAGE_SIZE 48

static_assert(GPS_BAUD == 9600 || GPS_BAUD == 19200 || GPS_BAUD == 31250 || GPS_BAUD == 38400,
              "NeoSWSerial supports 9600, 19200, 31250 or 38400 baud only");

#ifndef PIN_MATRIX_CS
#define PIN_MATRIX_CS SS   // D10
#endif

#ifndef PIN_GPS_RX
#define PIN_GPS_RX 8       // GPS module TX goes here
#endif

#ifndef PIN_GPS_TX
#define PIN_GPS_TX 9       // NeoSWSerial drives it high as its TX pin; leave free or wire to GPS RX
#endif

#ifndef PIN_BUTTON
#define PIN_BUTTON 2
#endif

#ifndef PIN_BUZZER
#define PIN_BUZZER 3
#endif

#ifndef PIN_LDR
#define PIN_LDR A1         // not A0: seedRandom() reads its noise
#endif

// The buzzer tone comes from Timer2 in hardware, with no interrupt, so nothing
// extra runs next to the GPS software serial. NeoSWSerial at 16 MHz only reads
// Timer0, and nothing else here uses Timer2. ATmega328P datasheet, Timer/Counter2:
// in CTC mode OC2B (D3) toggles at each compare match.
static_assert(PIN_BUZZER == 3, "On the Nano the buzzer must be on D3, the Timer2 output B pin");

// GPS port on its own pins, so D0 and D1 stay free for USB upload and
// the debug log. Built on first use, not before setup().
inline NeoSWSerial& gpsSerial() {
  static NeoSWSerial port(PIN_GPS_RX, PIN_GPS_TX);
  return port;
}

inline void gpsBegin() {
  gpsSerial().begin(GPS_BAUD);
}

inline void spiBegin() {
  SPI.begin();
}

// The AVR EEPROM is written byte by byte, no buffer to set up or flush.
inline void storageBegin() {}
inline bool storageCommit() { return true; }

// No loop watchdog on the Nano
inline void loopWatchdogBegin() {}
inline void loopAlive() {}

// A 16-bit xorshift for the start up sparkle, in place of the C library random()
// (328 B of flash on the Nano).
inline uint16_t& randomState() {
  static uint16_t state = 1;
  return state;
}

// Noise of the unconnected A0 pin. + 1: a state of 0 would stay 0.
inline void seedRandom() {
  randomState() = analogRead(A0) + 1;
}

inline uint8_t randomBelow(uint8_t n) {
  uint16_t& s = randomState();
  s ^= s << 7;
  s ^= s >> 9;
  s ^= s << 8;
  return s % n;
}

inline void buzzerBegin() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
}

// Tone = F_CPU / (2 x 64 x (OCR2A + 1)): 489 Hz to 62.5 kHz with the clock / 64 prescaler.
inline void buzzerTone(uint16_t hz) {
  TCCR2B = 0;  // stop Timer2 while it changes
  if (hz == 0) {
    TCCR2A = 0;  // OC2B off, the pin follows PORTD again
    digitalWrite(PIN_BUZZER, LOW);
    return;
  }
  uint32_t top = F_CPU / (2UL * 64 * hz);
  if (top > 256) top = 256;
  if (top < 1) top = 1;
  TCCR2A = _BV(COM2B0) | _BV(WGM21);  // CTC mode, toggle OC2B on compare match
  OCR2A = top - 1;
  OCR2B = 0;
  TCNT2 = 0;
  TCCR2B = _BV(CS22);  // clock / 64
}

inline void ldrBegin() {}

inline uint16_t ldrRead() {
  return analogRead(PIN_LDR);
}

inline uint8_t buttonPin() {
  return PIN_BUTTON;
}

inline uint8_t matrixCsPin() {
  return PIN_MATRIX_CS;
}

#elif defined(ARDUINO_ARCH_ESP8266)

// Wemos D1 mini (ESP8266). The matrix is on hardware SPI:
// DIN = D7 (GPIO13), CLK = D5 (GPIO14). The ESP8266 has one full UART,
// and Serial.swap() would move its RX to GPIO13, the SPI data pin, so
// the GPS uses the core's software serial port.

#include <EEPROM.h>
#include <SoftwareSerial.h>
#include <user_interface.h>

#define HAS_WIFI 1
#define STORAGE_SIZE 1024

#ifndef PIN_MATRIX_CS
#define PIN_MATRIX_CS SS   // D8 / GPIO15
#endif

#ifndef PIN_GPS_RX
#define PIN_GPS_RX 4       // D2; GPS module TX goes here
#endif

#ifndef PIN_BUTTON
#define PIN_BUTTON 0       // D3, a boot pin: do not hold the button while the power comes on
#endif

#ifndef PIN_BUZZER
#define PIN_BUZZER 5       // D1
#endif

#ifndef PIN_LDR
#define PIN_LDR A0         // the only analog pin. The D1 mini scales 3.3 V on it to 0 to 1023
#endif

#define PIN_CHIP CHIP_ESP8266
#define CHIP_NAME "ESP8266"

#include "board_pins.h"

inline SoftwareSerial& gpsSerial() {
  static SoftwareSerial port(pinsNow()[ROLE_GPS], -1);   // receive only
  return port;
}

// Receive only, with the pin's pull-up on (the default), so a clock with no GPS module
// reads a quiet line and not noise. The interrupt keeps the time of each level change
// in a buffer of 4 bytes per change until readGps() turns them into characters: 2048
// changes hold about 400 ms of GPS data at 9600 baud, longer than the Wi-Fi and web
// work blocks the loop. Left at 0, its size would be 10 times the 512 characters: 20 KB.
inline void gpsBegin() {
  gpsSerial().begin(GPS_BAUD, SWSERIAL_8N1, pinsNow()[ROLE_GPS], -1, false, 512, 2048);
}

inline void spiBegin() {
  SPI.begin();
}

// EEPROM lives in one flash sector, buffered in RAM.
inline void storageBegin() {
  EEPROM.begin(STORAGE_SIZE);
}

inline bool storageCommit() {
  return EEPROM.commit();
}

// random() uses the hardware random number generator until randomSeed() is called.
inline void seedRandom() {}

inline uint8_t randomBelow(uint8_t n) {
  return random(n);
}

inline uint32_t hardwareRandom() {
  return RANDOM_REG32;
}

// The D1 mini runs at 80 MHz. 160 MHz is not offered until it is checked on a board.
const uint8_t CPU_TOP_MHZ = 80;
inline uint8_t cpuOwnMhz() {
  return 80;
}
inline void setCpuSpeed(uint8_t) {}

// The core's soft watchdog (about 3 s) and the chip's (about 8 s) already restart a loop
// that hangs. delay(), yield() and each return from loop() feed them.
inline void loopWatchdogBegin() {}
inline void loopAlive() {}

// The station MAC, as WiFi.macAddress() reads it
inline void readMac(uint8_t* mac) {
  wifi_get_macaddr(STATION_IF, mac);
}

inline uint32_t uptimeSeconds() {
  return (uint32_t)(micros64() / 1000000ULL);
}

inline uint32_t freeHeap() {
  return ESP.getFreeHeap();
}

inline void buzzerBegin() {
  pinMode(pinsNow()[ROLE_BUZZER], OUTPUT);
  digitalWrite(pinsNow()[ROLE_BUZZER], LOW);
}

// The core's waveform generator; noTone() also drives the pin low.
inline void buzzerTone(uint16_t hz) {
  if (hz == 0) noTone(pinsNow()[ROLE_BUZZER]);
  else tone(pinsNow()[ROLE_BUZZER], hz);
}

inline void ldrBegin() {}

inline uint16_t ldrRead() {
  return analogRead(PIN_LDR);  // A0 is the only analog pin, so it never moves
}

#elif defined(ARDUINO_ARCH_ESP32)

// ESP32 family (classic, S2, S3, C3, C6). The board's own matrix pins are its
// default SPI pins; each env in platformio.ini sets PIN_GPS_RX, PIN_BUTTON,
// PIN_BUZZER and PIN_LDR, because one core block cannot tell the boards apart.

#include <EEPROM.h>
#include <esp_mac.h>
#include <esp_task_wdt.h>

#define HAS_WIFI 1
#define STORAGE_SIZE 1024

#ifndef PIN_MATRIX_CS
#define PIN_MATRIX_CS SS
#endif

#ifndef PIN_GPS_RX
#error "Set PIN_GPS_RX for this board in platformio.ini, for example -D PIN_GPS_RX=16"
#endif

#if !defined(PIN_BUTTON) || !defined(PIN_BUZZER) || !defined(PIN_LDR)
#error "Set PIN_BUTTON, PIN_BUZZER and PIN_LDR for this board in platformio.ini, for example -D PIN_BUTTON=27 -D PIN_BUZZER=25 -D PIN_LDR=34"
#endif

#if CONFIG_IDF_TARGET_ESP32
#define PIN_CHIP CHIP_ESP32
#define CHIP_NAME "ESP32"
#elif CONFIG_IDF_TARGET_ESP32S2
#define PIN_CHIP CHIP_ESP32S2
#define CHIP_NAME "ESP32-S2"
#elif CONFIG_IDF_TARGET_ESP32S3
#define PIN_CHIP CHIP_ESP32S3
#define CHIP_NAME "ESP32-S3"
#elif CONFIG_IDF_TARGET_ESP32C3
#define PIN_CHIP CHIP_ESP32C3
#define CHIP_NAME "ESP32-C3"
#elif CONFIG_IDF_TARGET_ESP32C6
#define PIN_CHIP CHIP_ESP32C6
#define CHIP_NAME "ESP32-C6"
#else
#error "PinRules.h has no pin list for this chip yet"
#endif

#include "board_pins.h"

inline HardwareSerial& gpsSerial() {
  return Serial1;
}

// Receive only: TX -1 leaves the UART TX pin unassigned. The pull-up on the RX pin
// gives a quiet line when no GPS module is plugged in. 1024 bytes hold about 1 second
// of GPS data at 9600 baud, longer than the Wi-Fi and web work blocks the loop. Both
// must be set before begin().
inline void gpsBegin() {
  Serial1.setRxBufferSize(1024);
  Serial1.enableRxInternalPull(true);
  Serial1.begin(GPS_BAUD, SERIAL_8N1, pinsNow()[ROLE_GPS], -1);
}

// No MISO: the MAX7219 only receives. Pins other than the board's SPI pins go
// through the GPIO matrix, which carries far more than the 4 MHz the matrix uses
// (MAX72XX_SPI_HZ).
inline void spiBegin() {
  SPI.begin(pinsNow()[ROLE_CLK], -1, pinsNow()[ROLE_DIN], -1);
}

// EEPROM is kept in NVS, buffered in RAM.
inline void storageBegin() {
  EEPROM.begin(STORAGE_SIZE);
}

inline bool storageCommit() {
  return EEPROM.commit();
}

// random() uses the hardware random number generator until randomSeed() is called.
inline void seedRandom() {}

inline uint8_t randomBelow(uint8_t n) {
  return random(n);
}

inline uint32_t hardwareRandom() {
  return esp_random();
}

// The station MAC
inline void readMac(uint8_t* mac) {
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
}

#if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32C6
const uint8_t CPU_TOP_MHZ = 160;
#else
const uint8_t CPU_TOP_MHZ = 240;
#endif

// Read at the first call, before setCpuSpeed() changes it
inline uint8_t cpuOwnMhz() {
  static const uint8_t own = (uint8_t)getCpuFrequencyMhz();
  return own;
}

inline void setCpuSpeed(uint8_t mhz) {
  cpuOwnMhz();
  setCpuFrequencyMhz(mhz);  // returns at once when it runs at that speed already
}

inline uint32_t uptimeSeconds() {
  return (uint32_t)(esp_timer_get_time() / 1000000LL);
}

// The loop watchdog restarts the clock when the loop has not come round for this long. The
// waits that do not feed it take a few seconds at most: a request or a POST body that comes
// in slowly, a Home Assistant broker connect. Longer work feeds it or runs in pieces: a scroll
// (waitMs()), a firmware upload (each piece), the web page (sent from webLoop()).
const uint32_t LOOP_WATCHDOG_MS = 30000;

// The core starts the task watchdog with 5 s and a restart, and watches only the idle task
// of the first core on the two core chips. This sets 30 s for all of them and adds the loop
// task. The core then feeds it before each loop(). A restart shows as "watchdog" on the
// System screen. On trial it also brings the old firmware back.
inline void loopWatchdogBegin() {
  esp_task_wdt_config_t config = {};
  config.timeout_ms = LOOP_WATCHDOG_MS;
  #if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0
  config.idle_core_mask |= 1 << 0;
  #endif
  #if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1
  config.idle_core_mask |= 1 << 1;
  #endif
  config.trigger_panic = true;
  esp_task_wdt_reconfigure(&config);
  enableLoopWDT();
}

// For a wait inside the loop that may take longer than LOOP_WATCHDOG_MS: a scroll, an upload
inline void loopAlive() {
  esp_task_wdt_reset();
}

inline uint32_t freeHeap() {
  return ESP.getFreeHeap();
}

// LEDC in hardware. On the S2 mini, C3 and C6 the buzzer pin is the board's
// SPI MISO pin, which is free because spiBegin() passes -1 for MISO.
inline void buzzerBegin() {
  ledcAttach(pinsNow()[ROLE_BUZZER], 2000, 10);
  ledcWrite(pinsNow()[ROLE_BUZZER], 0);
}

// ledcWriteTone() with 0 sets the duty to 0, so the pin stays low.
inline void buzzerTone(uint16_t hz) {
  ledcWriteTone(pinsNow()[ROLE_BUZZER], hz);
}

// 10 bits like the other boards. The light sensor is on an ADC1 pin: ADC2 does not
// work with Wi-Fi on.
inline void ldrBegin() {
  analogReadResolution(10);
}

inline uint16_t ldrRead() {
  return analogRead(pinsNow()[ROLE_LDR]);
}

#else
#error "board.h has no block for this core yet"
#endif

// The serial monitor, and on the Wi-Fi boards also the install page's Wi-Fi setup
inline void serialBegin() {
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  // Serial on the chip's own USB port (S3 super mini, C3). Plugged into a computer with no
  // program reading the port, each print waited up to 2 s and the web page stopped
  // answering. Now a print never waits and is dropped when nobody reads. 2 KB holds the
  // longest Improv reply, the network list.
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
#elif ARDUINO_USB_CDC_ON_BOOT
  // Serial over USB on the S2 mini. With a program that opened the port and stopped
  // reading, each write waited 250 ms. Its send buffer is only 64 bytes, so a write must
  // still wait a little for the computer to take an Improv reply in pieces.
  Serial.setTxTimeoutMs(20);
#endif
  Serial.begin(115200);
}

// The button goes to GND and uses the internal pull-up, so it reads LOW while pressed
inline void buttonBegin() {
  pinMode(buttonPin(), INPUT_PULLUP);
}

// Forced inline: as a call, the Nano with LDR or sun options grew by 2 to 6 bytes
__attribute__((always_inline)) inline bool buttonDown() {
  return digitalRead(buttonPin()) == LOW;
}

// tools/build_info.py sets this: the env name. It also sets FIRMWARE_NAME, which has no
// stand-in here: it must be the install page's name. The version is fwVersion().
#ifndef FIRMWARE_BOARD
#define FIRMWARE_BOARD "unknown"
#endif

#endif // BOARD_H
