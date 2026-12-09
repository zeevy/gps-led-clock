/**
 * @file ClockTime.cpp
 * @brief The clock's own time: where it comes from, the local time and the time format
 * @license MIT
 */

#include "ClockTime.h"

#include <Arduino.h>

#include "Alerts.h"
#include "ClockApi.h"
#include "Display.h"
#include "Gps.h"
#include "ImprovSerial.h"
#include "Storage.h"
#include "WifiNet.h"

#if HAS_WIFI
#include <TimeZone.h>
#include <WifiJoin.h>

const unsigned long GPS_TIME_FRESH_MS = 60000;      // the GPS gave the time this recently: NTP is not needed
// NTP comes every NTP_WAKE_EVERY_MS: its time holds that much longer, so one failed try
// does not lose the time
const unsigned long NTP_HOLDOVER_MS = CLOCK_HOLDOVER_MS + NTP_WAKE_EVERY_MS;
#endif

static OwnClock ownClock;         // The GPS time plus the time since then
static bool timeValid = false;    // The clock has the time: from the GPS in the last hour, or a test time
static bool testTime = false;     // A test time from the serial monitor is set, and the GPS does not change it
static uint32_t utcSeconds;       // Current UTC time, in seconds from 2000-01-01
static DateTimeParts localTime;   // Current local time, split into year, month, day, hour and so on
static bool is24Hour = false;

#if HAS_WIFI
static bool gpsTimeFresh = false;         // the GPS set the clock in the last GPS_TIME_FRESH_MS
static uint32_t lastGpsTimeMs = 0;        // when the GPS last set the clock
static bool ntpTimeSeen = false;          // NTP set the clock at least once, for the serial monitor
static uint8_t timeSource = TIME_FROM_NONE;  // where the own clock got its time, for the web UI
static uint32_t timeSetMs = 0;               // when
#endif

bool timeIsValid() {
  return timeValid;
}

bool testTimeOn() {
  return testTime;
}

const DateTimeParts& localTimeNow() {
  return localTime;
}

uint32_t utcNow() {
  return utcSeconds;
}

bool clockIs24Hour() {
  return is24Hour;
}

void useTimeFormat(bool format24) {
  is24Hour = format24;
}

/**
 * Sets the own clock, and on the Wi-Fi boards notes where the time came from and when
 * @param limitMs how long the clock runs on without a new time, 0 for no limit
 * @param source a TimeSource (ClockLogic.h)
 */
static void setOwnClock(uint32_t utc, uint32_t secondStartMs, uint32_t limitMs, uint8_t source) {
  ownClock.set(utc, secondStartMs, limitMs);
  #if HAS_WIFI
  timeSource = source;
  timeSetMs = millis();
  #else
  (void)source;
  #endif
}

/**
 * Sets the own clock from the GPS each time an RMC sentence brings a new date and time.
 * The clock then runs on for CLOCK_HOLDOVER_MS without the GPS.
 */
void syncClockFromGps() {
  uint32_t seconds;
  if (testTime || !gpsTakeTime(&seconds)) return;
  setOwnClock(seconds, millis(), CLOCK_HOLDOVER_MS, TIME_FROM_GPS);
  #if HAS_WIFI
  gpsTimeFresh = true;
  lastGpsTimeMs = timeSetMs;
  netGpsTime(seconds, lastGpsTimeMs);
  #endif
}

void updateClock(uint32_t nowMs) {
  timeValid = ownClock.update(nowMs);
}

#if HAS_WIFI
/**
 * True while the GPS gives the time. Then NTP is stopped. The flag clears once the time
 * is old, so the millis() wrap after 49.7 days cannot make an old time look new.
 */
bool gpsHasTime() {
  if (gpsTimeFresh && millis() - lastGpsTimeMs >= GPS_TIME_FRESH_MS) gpsTimeFresh = false;
  return gpsTimeFresh;
}

/**
 * Sets the own clock from NTP, while the GPS gives no time. NTP runs every 30
 * minutes, so the clock stays valid for as long as the network works.
 */
void syncClockFromNtp() {
  uint32_t seconds, secondStartMs;
  if (!netTakeNtpTime(&seconds, &secondStartMs) || testTime || gpsHasTime()) return;
  setOwnClock(seconds, secondStartMs, NTP_HOLDOVER_MS, TIME_FROM_NTP);
  ntpTimeSeen = true;
}
#endif

/** Local time minus UTC, in seconds, at a moment in UTC. The Wi-Fi boards use the zone rule. */
static long utcOffsetSeconds(uint32_t utc) {
  #if HAS_WIFI
  return zoneOffsetSeconds(utc);
  #else
  (void)utc;
  return UTC_OFFSET_SECONDS;
  #endif
}

#if ENABLE_SERIAL_DEBUG || HAS_WIFI
/** UTC from a local time, for the test commands and the sun times. */
uint32_t utcFromLocal(uint32_t local) {
  #if HAS_WIFI
  // The offset at about that moment, then again at the moment it gives
  return local - zoneOffsetSeconds(local - zoneOffsetSeconds(local));
  #else
  return local - UTC_OFFSET_SECONDS;
  #endif
}
#endif

uint32_t localSecondsNow() {
  return ownClock.seconds() + utcOffsetSeconds(ownClock.seconds());
}

void updateLocalTime() {
  utcSeconds = ownClock.seconds();
  localTime = dateTimeFromSeconds(utcSeconds + utcOffsetSeconds(utcSeconds));
}

#if !HAS_WIFI
/** Switches between 12 and 24 hour format, saves it in EEPROM and scrolls the new format. */
static void toggleTimeFormat() {
  is24Hour = !is24Hour;
  writeTimeFormat(is24Hour);
  storageCommit();
  scrollText(is24Hour ? F("24H FORMAT") : F("12H FORMAT"));
}

/** Switches the time format after POWER_CYCLE_THRESHOLD starts in a row were cut short. */
void checkPowerCycles() {
  if (countShortStart()) toggleTimeFormat();
}
#endif

#if HAS_WIFI
void clockSetPhoneTime(uint32_t utc2000, uint32_t secondStartMs) {
  testTime = false;
  setOwnClock(utc2000, secondStartMs, 0, TIME_FROM_PHONE);  // no time limit
  alarmsTimeJumped();  // as after a start: alarms passed by the jump do not ring
  remindersTimeJumped();
  debugLine(F("TIME FROM THE PHONE"));
}

uint8_t timeSourceNow() {
  return timeValid ? timeSource : (uint8_t)TIME_FROM_NONE;
}

void timeFillView(StateView* view, uint32_t nowMs) {
  if (timeValid) {
    uint32_t utc = ownClock.seconds();
    view->utc1970 = utc + SECONDS_1970_TO_2000;
    view->offsetSeconds = utcOffsetSeconds(utc);
    view->source = timeSource;
    view->agoSeconds = (nowMs - timeSetMs) / 1000;
  } else {
    view->source = TIME_FROM_NONE;
    view->agoSeconds = -1;
  }
  view->is24Hour = is24Hour;
}
#endif

#if ENABLE_SERIAL_DEBUG
/**
 * Prints one GPS status line, for example "GPS chars=12127 ok=444 bad=0 sats=0".
 *
 * chars stays at 0: nothing arrives. Check the wire from GPS TX to the GPS pin, and the GPS power.
 * bad keeps going up: the GPS sends at another baud rate than GPS_BAUD.
 * sats is the satellites used for a position fix. Indoors it is often 0, and that is fine.
 * In BRIGHTNESS_LDR mode the line ends with the light sensor reading, for LDR_DARK and LDR_BRIGHT.
 * On the Wi-Fi boards it also shows the Wi-Fi state and where the time comes from: gps, ntp,
 * test or none.
 */
void printGpsStatus() {
  Serial.print(F("GPS chars="));
  Serial.print(gpsChars());
  Serial.print(F(" ok="));
  Serial.print(gpsGoodSentences());
  Serial.print(F(" bad="));
  Serial.print(gpsBadSentences());
  Serial.print(F(" sats="));
  Serial.print(gpsSatsUsed());
  #if USE_LDR
  if (brightnessMode() == BRIGHTNESS_LDR) {
    Serial.print(F(" ldr="));
    Serial.print(ldrRead());
  }
  #endif
  #if HAS_WIFI
  Serial.print(F(" wifi="));
  Serial.print(netStateName());
  Serial.print(F(" time="));
  Serial.print(testTime ? F("test") : gpsHasTime() ? F("gps") : ntpTimeSeen && timeValid ? F("ntp")
               : timeSource == TIME_FROM_PHONE && timeValid ? F("phone") : F("none"));
  #endif
  Serial.println();
}

/**
 * Runs one test command from the serial monitor (see config.h): sets a test time in
 * local time, or goes back to the GPS time.
 * @return false if the line is not a command
 */
static bool runClockCommand(const char* line) {
  ClockCommand command;
  if (!parseClockCommand(line, &command)) return false;

  // Each command starts with no alarm ringing or done and no reminder cleared, so a test
  // time always rings and beeps. 'g' then reads the saved days back.
  clearEventsForTest();

  if (command.type == 'g') {
    testTime = false;
    ownClock.clear();  // the next GPS sentence sets it
    #if HAS_WIFI
    timeSource = TIME_FROM_NONE;
    netSyncNow();      // or NTP, without GPS time
    #endif
    loadEventDays();
    debugLine(F("BACK TO GPS TIME"));
    return true;
  }

  // Start from the clock's local time, or from 1 January of FIRST_YEAR without one
  uint32_t local = timeValid ? localSecondsNow() : secondsSince2000(FIRST_YEAR, 1, 1, 0, 0, 0);
  uint32_t secondOfDay = local % 86400UL;
  if (command.type == 't') {
    local = local - secondOfDay + command.hour * 3600UL + command.minute * 60UL + command.second;
  } else {
    local = secondsSince2000(command.year, command.month, command.day, 0, 0, 0) + secondOfDay;
  }
  testTime = true;
  setOwnClock(utcFromLocal(local), millis(), 0, TIME_FROM_TEST);  // no time limit
  alarmsTimeJumped();  // alarms passed by the jump do not ring, as after a start
  debugLine(F("TEST TIME SET"));
  return true;
}

/** Takes one character from the serial monitor and runs a command at each line end. */
static void readCommandChar(char c) {
  static char line[16];  // the longest command, "d 2026-12-07", is 12 characters
  static uint8_t length = 0;
  static bool tooLong = false;
  if (c == '\r') return;
  if (c != '\n') {
    if (length < sizeof(line) - 1) line[length++] = c;
    else tooLong = true;
    return;
  }
  line[length] = '\0';
  if (length > 0 && (tooLong || !runClockCommand(line))) {
    debugLine(F("COMMANDS: t HH:MM:SS, d YYYY-MM-DD, g"));
  }
  length = 0;
  tooLong = false;
}
#endif

#if ENABLE_SERIAL_DEBUG || HAS_WIFI
void readSerial() {
  #if HAS_WIFI
  uint32_t now = millis();
  #endif
  while (Serial.available()) {
    uint8_t c = Serial.read();
    #if HAS_WIFI
    if (improvTakeByte(c, now)) continue;
    #endif
    #if ENABLE_SERIAL_DEBUG
    readCommandChar((char)c);
    #endif
  }
}
#endif
