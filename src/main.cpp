/**
 * @file main.cpp
 * @brief GPS clock with a 32x8 LED matrix (4 MAX7219 modules).
 *
 * What it does:
 * - Takes the time from the GPS and adds the time zone offset. It needs only the GPS
 *   time, not a position fix, so it works indoors.
 * - Shows hours and minutes. A digit slides in when it changes and the colon blinks.
 *   In 12 hour mode the bottom right pixel is on after noon (PM).
 * - Every DATE_DISPLAY_INTERVAL_MS it scrolls the date and today's reminders, then one
 *   of these in turn: the moon phase with a picture of the moon, sunrise and sunset,
 *   the satellites in view, or the countdowns.
 * - Saves the GPS position the first time it has a fix, and again when it moves more
 *   than 1 km. Sunrise and sunset come from the saved one, so they work indoors.
 * - Keeps its own clock: after the GPS time stops it runs on for CLOCK_HOLDOVER_MS
 *   (1 hour). Then it scrolls "WAITING FOR GPS TIME" and the satellites in view.
 *   Without any GPS data it scrolls NO_GPS_DATA_MESSAGE.
 * - Lower brightness at night: by the hours, or from sunset to sunrise. Or the brightness
 *   follows a light sensor (LDR).
 * - Alarms from config.h. The time blinks and the buzzer sounds. A short press of
 *   the button snoozes, a 2 second hold stops it for the day. A short press with
 *   no alarm scrolls the date now.
 * - Reminders from config.h: a beep and a scroll at their time. Then they scroll with
 *   the date until a short press clears them or the day ends.
 * - An hourly chime, off by default.
 * - 12 or 24 hour format. Nano: cut the power during the start up animation 5 times in
 *   a row, and the next start switches the format. Wi-Fi boards: the setup page.
 * - Wi-Fi boards (ESP32, D1 mini): a setup hotspot to pick the Wi-Fi, the time from the
 *   internet (NTP) while the GPS gives none, and a time zone rule with daylight saving.
 *   A 5 second hold scrolls the address, a 10 second hold opens the hotspot. The Wi-Fi
 *   code is in WifiNet.cpp.
 *
 * Settings are in config.h, pins in board.h, and the logic that needs no hardware
 * (date maths, moon, sun, light sensor, text, alarms, reminders, button, sounds, the rule
 * table, Wi-Fi rules, saved settings, time zones) in lib/ClockLogic.
 * setup() and loop() are at the end of this file.
 *
 * @author zeevy
 * @license MIT
 */

#include <Arduino.h>
#include <EEPROM.h>
#include <limits.h>
#include <Adafruit_GFX.h>  // must come before Max72xxPanel.h, which uses it
#include <Max72xxPanel.h>
#include <TinyGPS++.h>
#include <ClockLogic.h>
#include <Events.h>
#include <Button.h>
#include <Sound.h>
#include <Rules.h>
#include <Reminders.h>
#include <Sun.h>
#include <LightSensor.h>
#include <FlashTables.h>
#include <Settings.h>
#include <TimeZone.h>
#include <WifiJoin.h>

#include "config.h"
#include "board.h"
#include "WifiNet.h"

// ============================================================================
// FIXED VALUES (the settings are in config.h)
// ============================================================================

const int MATRIX_MODULES = 4;                   // 8x8 modules in one row: 32x8 pixels
const int CHAR_WIDTH = 6;                       // 5x7 font: 5 columns per letter plus 1 blank column
const unsigned long CLOCK_REFRESH_MS = 500;     // The clock is redrawn and the colon toggles this often
const unsigned long SCROLL_FRAME_MS = 35;       // Scrolling text moves 1 pixel this often
const unsigned long DIGIT_SLIDE_FRAME_MS = 25;  // A changing digit moves 1 pixel this often
const unsigned long ICON_HOLD_MS = 2000;        // The moon scroll pauses this long with the moon on screen
const unsigned long EVENT_CHECK_MS = 50;        // Alarms and the chime are checked this often
const unsigned long LDR_READ_MS = 200;          // The light sensor is read this often

// Left edge of each digit of the time. The colon is a 2x2 block at x 14-15, y 3-4.
const int HOUR_TENS_X = 1;
const int HOUR_ONES_X = 7;
const int MINUTE_TENS_X = 18;
const int MINUTE_ONES_X = 25;

// EEPROM layout (board.h STORAGE_SIZE must cover it)
const int EEPROM_TIME_FORMAT_ADDR = 0;    // 1 byte: 1 = 24 hour, anything else = 12 hour
#if HAS_WIFI
// The Wi-Fi boards keep everything else in one settings struct (lib/ClockLogic/Settings.h).
// They have no start counter: the setup page switches 12/24 hour.
const int EEPROM_SETTINGS_ADDR = 16;
static_assert(EEPROM_SETTINGS_ADDR + sizeof(Settings) <= STORAGE_SIZE, "board.h: STORAGE_SIZE is too small");
const uint8_t MAX_ALARMS = SETTINGS_MAX_ALARMS;
static_assert(MAX_REMINDERS == SETTINGS_MAX_REMINDERS, "Settings.h: make room for every reminder");
const unsigned long SETTINGS_SAVE_DELAY_MS = 3000;  // a change is saved this long after the last one, so a burst of changes writes the flash once
const unsigned long GPS_TIME_FRESH_MS = 60000;      // the GPS gave the time this recently: NTP is not needed
// NTP comes every NTP_WAKE_EVERY_MS: its time holds that much longer, so one failed try
// does not lose the time
const unsigned long NTP_HOLDOVER_MS = CLOCK_HOLDOVER_MS + NTP_WAKE_EVERY_MS;
#else
const long UTC_OFFSET_SECONDS = (TIMEZONE_OFFSET_HOURS * 60L + TIMEZONE_OFFSET_MINUTES) * 60L;
const int EEPROM_POWER_CYCLE_ADDR = 1;    // 4 bytes: starts in a row that were cut short
const uint32_t POWER_CYCLE_THRESHOLD = 5; // After this many cut short starts, the next start switches 12/24 hour
const int EEPROM_ALARM_DONE_ADDR = 16;    // 2 bytes per alarm: the local day it was last stopped
const uint8_t MAX_ALARMS = 4;
const int EEPROM_REMINDER_CLEARED_ADDR = EEPROM_ALARM_DONE_ADDR + 2 * MAX_ALARMS;  // 2 bytes per reminder: the local day it was last cleared
const int EEPROM_POSITION_ADDR = EEPROM_REMINDER_CLEARED_ADDR + 2 * MAX_REMINDERS;  // 8 bytes: the latitude and longitude, 2 floats (see Position)
static_assert(EEPROM_POSITION_ADDR + 8 <= STORAGE_SIZE, "board.h: STORAGE_SIZE is too small");
#endif

// The sun code is left out when nothing uses it
#define USE_SUN (ENABLE_SUN_TIMES || BRIGHTNESS_MODE == BRIGHTNESS_SUN)

// Alarms from config.h
#ifdef ALARM_LIST
const AlarmSetting ALARMS[] = { ALARM_LIST };
const uint8_t ALARM_COUNT = sizeof(ALARMS) / sizeof(ALARMS[0]);
#else
const AlarmSetting* const ALARMS = nullptr;
const uint8_t ALARM_COUNT = 0;
#endif
static_assert(ALARM_COUNT <= MAX_ALARMS, "config.h: ALARM_LIST has room for 4 alarms, 8 on the Wi-Fi boards");

// Reminders from config.h, kept in flash
#ifdef REMINDER_LIST
const Reminder REMINDERS[] IN_FLASH = { REMINDER_LIST };
const uint8_t REMINDER_COUNT = sizeof(REMINDERS) / sizeof(REMINDERS[0]);
#else
const Reminder* const REMINDERS = nullptr;
const uint8_t REMINDER_COUNT = 0;
#endif
static_assert(REMINDER_COUNT <= MAX_REMINDERS, "config.h: REMINDER_LIST has room for 8 reminders");

const EventTimes EVENT_TIMES = { ALARM_SNOOZE_MS, ALARM_AUTO_STOP_MS, ALARM_MISSED_MINUTES * 60UL };

// ============================================================================
// GLOBAL STATE
// ============================================================================

TinyGPSPlus gps;  // Parses the NMEA sentences from the GPS

// Satellites in view: field 3 of the GSV sentence of each satellite system.
// The NEO-6M sends GPGSV. Many clones also send BeiDou (BDGSV). For a GLONASS
// module add "GLGSV" here and in countSatsInView().
TinyGPSCustom satsInViewGps(gps, "GPGSV", 3);
TinyGPSCustom satsInViewBeidou(gps, "BDGSV", 3);

Max72xxPanel ledMatrix(PIN_MATRIX_CS, MATRIX_MODULES, 1);

OwnClock ownClock;         // The GPS time plus the time since then
bool timeValid = false;    // The clock has the time: from the GPS in the last hour, or a test time
bool testTime = false;     // A test time from the serial monitor is set, and the GPS does not change it
uint32_t utcSeconds;       // Current UTC time, in seconds from 2000-01-01
DateTimeParts localTime;   // Current local time, split into year, month, day, hour and so on
bool is24Hour = false;
bool colonOn = false;
unsigned long lastGoodSentenceMs = 0;  // When the last GPS sentence with a good checksum arrived
TimeDigits shownDigits;                // The digits on the screen now. A space means "draw it again".

AlarmState alarmStates[ALARM_COUNT > 0 ? ALARM_COUNT : 1];
TimedEvents events(ALARMS, alarmStates, ALARM_COUNT, EVENT_TIMES, ENABLE_HOURLY_CHIME,
                   NIGHT_START_HOUR, NIGHT_END_HOUR);
Button button;
SoundPlayer sound;
PressAction pendingAction = ACTION_NONE;  // A press that needs a scroll; loop() does it

uint16_t reminderClearedDays[REMINDER_COUNT > 0 ? REMINDER_COUNT : 1];
Reminders reminders(REMINDERS, reminderClearedDays, REMINDER_COUNT, ALARM_MISSED_MINUTES * 60UL);
bool reminderScrollDue = false;  // A reminder reached its time: loop() beeps and scrolls it

#if USE_SUN
struct Position {
  float latitude;
  float longitude;
};
Position saved = { NAN, NAN };  // The saved GPS position. NAN until the GPS had a fix once
uint16_t sunDay = NO_DAY;       // The local day of sunToday. NO_DAY: work it out again
SunTimes sunToday;
#endif

#if BRIGHTNESS_MODE == BRIGHTNESS_LDR
LightSensor lightSensor(LDR_DARK, LDR_BRIGHT, LED_BRIGHTNESS_LOW, LED_BRIGHTNESS_HIGH);
uint8_t lightLevel = LED_BRIGHTNESS_LOW;  // The brightness from the light sensor
#endif

// Goes up when an alarm or a reminder starts, or the reminders are cleared. A scroll
// stops when it changes.
uint8_t scrollBreaks = 0;

#if HAS_WIFI
Settings settings;                 // everything the Wi-Fi boards save, except the time format
bool settingsDirty = false;        // a change waits for SETTINGS_SAVE_DELAY_MS
uint32_t settingsChangedMs = 0;
bool formatScrollDue = false;      // the setup page changed 12/24 hour: loop() scrolls the new format
bool gpsTimeFresh = false;         // the GPS set the clock in the last GPS_TIME_FRESH_MS
uint32_t lastGpsTimeMs = 0;        // when the GPS last set the clock
bool ntpTimeSeen = false;          // NTP set the clock at least once, for the serial monitor
#endif

// ============================================================================
// GPS
// ============================================================================

/**
 * Feeds all waiting GPS characters to the parser.
 * At 9600 baud about 1 character arrives every millisecond. The Nano's software
 * serial buffer holds 63, so call this at least every 50 ms, also inside animations.
 */
void readGps() {
  while (gpsSerial().available()) {
    // encode() returns true when a sentence ends with a good checksum
    if (gps.encode(gpsSerial().read())) {
      lastGoodSentenceMs = millis();
    }
  }
}

void serviceEvents();
void debugLine(const __FlashStringHelper* text);

/**
 * Waits like delay(), but keeps reading the GPS and runs serviceEvents(), so no
 * characters are lost and the alarms, the button and the buzzer keep going.
 * It ends early when scrollBreaks changes, so a scroll can stop for an alarm or a reminder.
 * delay(1), not yield(), so lower priority tasks (the ESP32 idle task) also run
 * during a long scroll.
 */
void waitMs(unsigned long ms) {
  unsigned long start = millis();
  uint8_t breaks = scrollBreaks;
  do {
    readGps();
    serviceEvents();
    if (scrollBreaks != breaks) return;
    delay(1);
  } while (millis() - start < ms);
}

/**
 * Sets the own clock from the GPS each time an RMC sentence brings a new date
 * and time. The clock then runs on for CLOCK_HOLDOVER_MS without the GPS.
 *
 * Indoors the GPS often sees satellites but has no position fix. It still sends the
 * time, from a satellite it can decode or from its backup clock. So no fix is needed.
 * Without any time the GPS sends empty fields, which read as the year 2000, so the
 * year check filters that out.
 */
void syncClockFromGps() {
  if (testTime || !gps.date.isUpdated()) return;
  uint16_t year = gps.date.year();  // reading it clears isUpdated()
  if (!gps.date.isValid() || !gps.time.isValid() || year < MIN_VALID_GPS_YEAR) return;
  uint32_t seconds = secondsSince2000(year, gps.date.month(), gps.date.day(),
                                      gps.time.hour(), gps.time.minute(), gps.time.second());
  ownClock.set(seconds, millis(), CLOCK_HOLDOVER_MS);
  #if HAS_WIFI
  gpsTimeFresh = true;
  lastGpsTimeMs = millis();
  netGpsTime(seconds, lastGpsTimeMs);
  #endif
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
  ownClock.set(seconds, secondStartMs, NTP_HOLDOVER_MS);
  ntpTimeSeen = true;
}
#endif

/**
 * True if sentences with a good checksum arrived in the last GPS_NO_DATA_TIMEOUT_MS.
 * Noise or a wrong baud rate gives bad checksums, so that counts as no data.
 */
bool gpsSendingData() {
  return gps.passedChecksum() > 0 && millis() - lastGoodSentenceMs < GPS_NO_DATA_TIMEOUT_MS;
}

/**
 * Satellites in view over all systems. Each system sends its own GSV sentence.
 * Counts older than SATS_IN_VIEW_MAX_AGE_MS are skipped, for example a system the
 * GPS stopped reporting.
 */
int countSatsInView() {
  TinyGPSCustom* systems[] = { &satsInViewGps, &satsInViewBeidou };
  int total = 0;
  for (TinyGPSCustom* system : systems) {
    if (system->isValid() && system->age() < SATS_IN_VIEW_MAX_AGE_MS) {
      total += atoi(system->value());
    }
  }
  return total;
}

#if ENABLE_SERIAL_DEBUG
/**
 * Prints one GPS status line, for example "GPS chars=12127 ok=444 bad=0 sats=0".
 *
 * chars stays at 0: nothing arrives. Check the wire from GPS TX to PIN_GPS_RX, and the GPS power.
 * bad keeps going up: the GPS sends at another baud rate than GPS_BAUD.
 * sats is the satellites used for a position fix. Indoors it is often 0, and that is fine.
 * In BRIGHTNESS_LDR mode the line ends with the light sensor reading, for LDR_DARK and LDR_BRIGHT.
 * On the Wi-Fi boards it also shows the Wi-Fi state and where the time comes from: gps, ntp,
 * test or none.
 */
void printGpsStatus() {
  Serial.print(F("GPS chars="));
  Serial.print(gps.charsProcessed());
  Serial.print(F(" ok="));
  Serial.print(gps.passedChecksum());
  Serial.print(F(" bad="));
  Serial.print(gps.failedChecksum());
  Serial.print(F(" sats="));
  Serial.print(gps.satellites.isValid() ? gps.satellites.value() : 0);
  #if BRIGHTNESS_MODE == BRIGHTNESS_LDR
  Serial.print(F(" ldr="));
  Serial.print(ldrRead());
  #endif
  #if HAS_WIFI
  Serial.print(F(" wifi="));
  Serial.print(netStateName());
  Serial.print(F(" time="));
  Serial.print(testTime ? F("test") : gpsHasTime() ? F("gps") : ntpTimeSeen && timeValid ? F("ntp") : F("none"));
  #endif
  Serial.println();
}
#endif

// ============================================================================
// SCROLLING TEXT
// ============================================================================

/**
 * Scrolls a text from the right edge until it has left the screen on the left.
 * The GPS is read during the whole scroll. The scroll stops when scrollBreaks changes.
 *
 * @param text         the text to scroll
 * @param textInFlash  true if the text is in flash (F("...")), false if in RAM
 * @param icon         an 8x8 picture that scrolls after the text, or nullptr for none. One
 *                     byte per row, top bit = left pixel. The scroll pauses for ICON_HOLD_MS
 *                     when only the last word (for example "15%") and the picture are on
 *                     screen: the picture at the right edge, the word centred in the space
 *                     left of it. With a picture the text must be in RAM. The picture must
 *                     be in RAM and not const: drawBitmap() reads a const array from flash.
 */
void scrollTextAndIcon(const char* text, bool textInFlash, uint8_t* icon) {
  const __FlashStringHelper* flashText = reinterpret_cast<const __FlashStringHelper*>(text);

  #if ENABLE_SERIAL_DEBUG
  if (textInFlash) Serial.println(flashText);
  else Serial.println(text);
  #endif

  int textWidth = (textInFlash ? strlen_P(text) : strlen(text)) * CHAR_WIDTH;
  int scrollWidth = textWidth + CHAR_WIDTH;  // without a picture, a blank letter follows the text
  int iconOffset = 0;                        // where the picture starts, counted from the text start
  int holdX = INT_MIN;                       // text position for the pause, none without a picture

  if (icon) {
    const char* lastSpace = strrchr(text, ' ');
    int lastWordChars = strlen(lastSpace ? lastSpace + 1 : text);
    int lastWordOffset = textWidth - lastWordChars * CHAR_WIDTH;  // where the last word starts in the text
    int spaceLeftOfIcon = ledMatrix.width() - MOON_ICON_SIZE;
    int lastWordPixels = lastWordChars * CHAR_WIDTH - 1;           // without the blank column of its last letter
    int lastWordScreenX = (spaceLeftOfIcon - lastWordPixels) / 2;  // centred in the space left of the picture

    // At the pause the word before the last one is off screen. The space before the last
    // word is CHAR_WIDTH wide, and for a last word of 2 or more letters lastWordScreenX
    // is at most CHAR_WIDTH.
    holdX = lastWordScreenX - lastWordOffset;
    iconOffset = spaceLeftOfIcon - holdX;
    scrollWidth = iconOffset + MOON_ICON_SIZE;
  }

  uint8_t breaks = scrollBreaks;
  ledMatrix.resendSettings();  // wakes up a module that reset and went blank
  for (int x = ledMatrix.width(); x >= -scrollWidth; x--) {
    ledMatrix.fillScreen(LOW);
    ledMatrix.setCursor(x, 0);
    if (textInFlash) ledMatrix.print(flashText);
    else ledMatrix.print(text);
    if (icon) ledMatrix.drawBitmap(x + iconOffset, 0, icon, MOON_ICON_SIZE, MOON_ICON_SIZE, HIGH);
    ledMatrix.write();

    if (x == holdX) waitMs(ICON_HOLD_MS);
    waitMs(SCROLL_FRAME_MS);
    if (scrollBreaks != breaks) break;
  }

  shownDigits = TimeDigits();  // The scroll wiped the clock, so all digits are drawn again
}

/** Scrolls a text that is in RAM, for example one made with snprintf. */
void scrollText(const char* text) {
  scrollTextAndIcon(text, false, nullptr);
}

/** Scrolls a text that is in flash, for example scrollText(F("HELLO")). */
void scrollText(const __FlashStringHelper* text) {
  scrollTextAndIcon(reinterpret_cast<const char*>(text), true, nullptr);
}

/**
 * Scrolls while the GPS sends data but has no time yet, for example
 * "WAITING FOR GPS TIME  11 SATS SEEN". If it stays at 0, move the antenna closer to a window.
 */
void scrollWaitingForTime() {
  char message[40];
  snprintf_P(message, sizeof(message), PSTR("WAITING FOR GPS TIME  %d SATS SEEN"), countSatsInView());
  scrollText(message);
}

// ============================================================================
// TIME
// ============================================================================

/** Local time minus UTC, in seconds, at a moment in UTC. The Wi-Fi boards use the zone rule. */
long utcOffsetSeconds(uint32_t utc) {
  #if HAS_WIFI
  return zoneOffsetSeconds(utc);
  #else
  (void)utc;
  return UTC_OFFSET_SECONDS;
  #endif
}

/** UTC from a local time, for the test commands. */
uint32_t utcFromLocal(uint32_t local) {
  #if HAS_WIFI
  // The offset at about that moment, then again at the moment it gives
  return local - zoneOffsetSeconds(local - zoneOffsetSeconds(local));
  #else
  return local - UTC_OFFSET_SECONDS;
  #endif
}

/** Local time in seconds from 2000-01-01, from the own clock. */
uint32_t localSecondsNow() {
  return ownClock.seconds() + utcOffsetSeconds(ownClock.seconds());
}

/** Turns the own clock (UTC) into utcSeconds and localTime. */
void updateLocalTime() {
  utcSeconds = ownClock.seconds();
  localTime = dateTimeFromSeconds(utcSeconds + utcOffsetSeconds(utcSeconds));
}

// ============================================================================
// SETTINGS (Wi-Fi boards)
// ============================================================================

#if HAS_WIFI
/** Reads the settings struct. Blank or old bytes give the defaults. */
void loadSettings() {
  uint8_t bytes[STORAGE_SIZE - EEPROM_SETTINGS_ADDR];
  for (size_t i = 0; i < sizeof(bytes); i++) bytes[i] = EEPROM.read(EEPROM_SETTINGS_ADDR + i);
  settingsFromBytes(bytes, sizeof(bytes), &settings);
}

/**
 * Writes the settings. EEPROM.write() marks a byte as changed only when it differs,
 * and the commit writes the flash only when one did. (EEPROM.put() on the ESP32 marks
 * every byte as changed.)
 */
void saveSettings() {
  settingsDirty = false;
  settingsStamp(&settings);
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&settings);
  for (size_t i = 0; i < sizeof(Settings); i++) EEPROM.write(EEPROM_SETTINGS_ADDR + i, bytes[i]);
  storageCommit();
}

/** Saves SETTINGS_SAVE_DELAY_MS after the last change. */
void settingsChanged() {
  settingsDirty = true;
  settingsChangedMs = millis();
}

bool timeFormatIs24Hour() {
  return is24Hour;
}

/** The setup page saved a network and the time format. */
void setupSaved(bool format24) {
  if (format24 != is24Hour) {
    is24Hour = format24;
    EEPROM.write(EEPROM_TIME_FORMAT_ADDR, is24Hour ? 1 : 0);
    formatScrollDue = true;
  }
  settingsChanged();
}
#endif

// ============================================================================
// POSITION, SUN AND BRIGHTNESS
// ============================================================================

#if USE_SUN
/** Reads the saved position. A blank EEPROM reads as NAN, which means no position yet. */
void loadPosition() {
  #if HAS_WIFI
  saved = { settings.latitude, settings.longitude };
  #else
  EEPROM.get(EEPROM_POSITION_ADDR, saved);
  #endif
}

/**
 * Saves the GPS position the first time the GPS has a fix, and again when it moves
 * more than 1 km. Indoors with no fix, the sun times use the saved one. Saving only
 * on a real move keeps the EEPROM writes rare.
 */
void updatePosition() {
  if (!gps.location.isUpdated()) return;
  float latitude = gps.location.lat();  // reading it clears isUpdated()
  float longitude = gps.location.lng();
  if (!gps.location.isValid() || !validPosition(latitude, longitude)) return;
  if (validPosition(saved.latitude, saved.longitude) &&
      !movedOver1Km(saved.latitude, saved.longitude, latitude, longitude)) return;

  saved = { latitude, longitude };
  #if HAS_WIFI
  settings.latitude = latitude;
  settings.longitude = longitude;
  settingsChanged();
  #else
  EEPROM.put(EEPROM_POSITION_ADDR, saved);
  storageCommit();
  #endif
  sunDay = NO_DAY;  // the sun times change with the place
  debugLine(F("POSITION SAVED"));
}

/** Today's sunrise and sunset, worked out once a day. nullptr until there is a position. */
const SunTimes* todaysSun() {
  if (!validPosition(saved.latitude, saved.longitude)) return nullptr;
  uint16_t today = localSecondsNow() / 86400UL;
  if (today != sunDay) {
    #if HAS_WIFI
    // The offset at noon, so a daylight saving change in the night does not move the day's times
    long offset = zoneOffsetSeconds(utcFromLocal(today * 86400UL + 43200UL));
    #else
    long offset = UTC_OFFSET_SECONDS;
    #endif
    sunToday = sunTimes(today, saved.latitude, saved.longitude, offset / 60);
    sunDay = today;
  }
  return &sunToday;
}
#endif

/**
 * Night by BRIGHTNESS_MODE: from sunset to sunrise once there is a position, else
 * from NIGHT_START_HOUR until NIGHT_END_HOUR.
 */
bool isNight() {
  #if BRIGHTNESS_MODE == BRIGHTNESS_SUN
  const SunTimes* sun = todaysSun();
  if (sun) return sunIsDown(*sun, localTime.hour * 60 + localTime.minute);
  #endif
  return isNightHour(localTime.hour, NIGHT_START_HOUR, NIGHT_END_HOUR);
}

/**
 * Low brightness at night and high in the day, or the light sensor's brightness in
 * BRIGHTNESS_LDR mode. A ringing alarm shows at high brightness.
 */
void updateBrightness() {
  static int shownBrightness = -1;
  #if BRIGHTNESS_MODE == BRIGHTNESS_LDR
  int brightness = lightLevel;
  #else
  int brightness = isNight() ? LED_BRIGHTNESS_LOW : LED_BRIGHTNESS_HIGH;
  #endif
  if (events.ringing()) brightness = LED_BRIGHTNESS_HIGH;
  if (brightness != shownBrightness) {
    ledMatrix.setIntensity(brightness);
    shownBrightness = brightness;
  }
}

#if BRIGHTNESS_MODE == BRIGHTNESS_LDR
/**
 * Reads the light sensor every LDR_READ_MS and sets the brightness. Called from
 * serviceEvents(), so the brightness also follows the light during a scroll.
 */
void readLightSensor(unsigned long now) {
  static unsigned long lastReadMs = 0;
  if (now - lastReadMs < LDR_READ_MS) return;
  lastReadMs = now;
  lightLevel = lightSensor.update(ldrRead());
  updateBrightness();
}
#endif

// ============================================================================
// CLOCK
// ============================================================================

/** Draws the colon and, in 12 hour mode, the PM pixel in the bottom right corner. */
void drawColonAndPm(bool colon) {
  if (!is24Hour) {
    ledMatrix.drawPixel(ledMatrix.width() - 1, ledMatrix.height() - 1, localTime.hour >= 12);
  }
  ledMatrix.fillRect(14, 3, 2, 2, colon);
}

/** Slides one digit: the old digit moves down and out while the new one comes in from the top. */
void slideDigit(char oldDigit, char newDigit, int x) {
  int height = ledMatrix.height();
  for (int y = 0; y <= height; y++) {
    ledMatrix.drawChar(x, y - height, newDigit, HIGH, LOW, 1);
    ledMatrix.drawChar(x, y, oldDigit, HIGH, LOW, 1);
    ledMatrix.write();
    waitMs(DIGIT_SLIDE_FRAME_MS);
  }
}

/**
 * Draws the time. Called every CLOCK_REFRESH_MS. Digits that changed slide in, the
 * colon toggles, and in 12 hour mode the bottom right pixel shows PM.
 */
void drawClock() {
  updateLocalTime();
  updateBrightness();
  ledMatrix.resendSettings();  // wakes up a module that reset and went blank

  TimeDigits newDigits = toDigits(localTime.hour, localTime.minute, localTime.second, is24Hour);
  if (newDigits.minOnes != shownDigits.minOnes) slideDigit(shownDigits.minOnes, newDigits.minOnes, MINUTE_ONES_X);
  if (newDigits.minTens != shownDigits.minTens) slideDigit(shownDigits.minTens, newDigits.minTens, MINUTE_TENS_X);
  if (newDigits.hourOnes != shownDigits.hourOnes) slideDigit(shownDigits.hourOnes, newDigits.hourOnes, HOUR_ONES_X);
  if (newDigits.hourTens != shownDigits.hourTens) slideDigit(shownDigits.hourTens, newDigits.hourTens, HOUR_TENS_X);

  #if ENABLE_SERIAL_DEBUG
  // Print the local time once a second, for example "2026-12-06T17:08:01"
  if (newDigits.secOnes != shownDigits.secOnes) {
    char timestamp[20];
    snprintf_P(timestamp, sizeof(timestamp), PSTR("%04u-%02u-%02uT%02u:%02u:%02u"),
               localTime.year, localTime.month, localTime.day,
               localTime.hour, localTime.minute, localTime.second);
    Serial.println(timestamp);
  }
  #endif
  shownDigits = newDigits;

  drawColonAndPm(colonOn);
  ledMatrix.write();
  colonOn = !colonOn;
}

/**
 * While an alarm rings, called every CLOCK_REFRESH_MS: the whole time blinks, at
 * day brightness. No slide animation, so each blink is quick.
 */
void drawRingingClock() {
  updateLocalTime();
  updateBrightness();
  ledMatrix.resendSettings();
  ledMatrix.fillScreen(LOW);
  colonOn = !colonOn;
  if (colonOn) {
    TimeDigits digits = toDigits(localTime.hour, localTime.minute, localTime.second, is24Hour);
    ledMatrix.drawChar(HOUR_TENS_X, 0, digits.hourTens, HIGH, LOW, 1);
    ledMatrix.drawChar(HOUR_ONES_X, 0, digits.hourOnes, HIGH, LOW, 1);
    ledMatrix.drawChar(MINUTE_TENS_X, 0, digits.minTens, HIGH, LOW, 1);
    ledMatrix.drawChar(MINUTE_ONES_X, 0, digits.minOnes, HIGH, LOW, 1);
    drawColonAndPm(true);
  }
  ledMatrix.write();
  shownDigits = TimeDigits();  // after the alarm the clock draws all digits again
}

// ============================================================================
// DATE, MOON AND SATELLITES
// ============================================================================

/** Scrolls the date, for example "SUN 6th DEC 2026". */
void scrollDate() {
  char message[20];
  formatDate(message, sizeof(message), localTime.weekday, localTime.day, localTime.month, localTime.year);
  scrollText(message);
}

/** Scrolls the moon phase with the moon picture after it, for example "WAXING GIBBOUS 85%". */
void scrollMoonPhase() {
  float cyclePart = moonCyclePart(utcSeconds);
  char message[24];
  formatMoonPhase(message, sizeof(message), cyclePart);

  uint8_t moonIcon[MOON_ICON_SIZE];  // not const, see scrollTextAndIcon()
  buildMoonIcon(cyclePart, moonIcon);
  scrollTextAndIcon(message, false, moonIcon);
}

/**
 * Scrolls the satellites in view, for example "12 SATS SEEN". Indoors the GPS often
 * sees satellites without a position fix, so this shows the GPS is fine.
 */
void scrollSatsSeen() {
  char message[16];
  snprintf_P(message, sizeof(message), PSTR("%d SATS SEEN"), countSatsInView());
  scrollText(message);
}

/** Scrolls a reminder, for example "12 DAYS TO CHRISTMAS" (see formatReminder()). */
void scrollReminder(const Reminder& reminder, uint8_t daysLeft) {
  char message[REMINDER_MESSAGE_SIZE];
  formatReminder(message, sizeof(message), reminder, daysLeft);
  scrollText(message);
}

/**
 * Scrolls the reminders that show today. A reminder with a countdown shows as
 * "TODAY: CHRISTMAS".
 */
void scrollTodaysReminders() {
  uint8_t breaks = scrollBreaks;
  for (uint8_t i = 0; i < REMINDER_COUNT && scrollBreaks == breaks; i++) {
    if (!(reminders.showing() & (1 << i))) continue;
    Reminder reminder;
    copyFromFlash(&reminder, &REMINDERS[i], sizeof(reminder));
    scrollReminder(reminder, 0);
  }
}

/**
 * Scrolls the countdowns that are on, for example "12 DAYS TO CHRISTMAS".
 * @return false when no countdown is on
 */
bool scrollCountdowns() {
  uint16_t today = localSecondsNow() / 86400UL;
  uint8_t breaks = scrollBreaks;
  bool scrolled = false;
  for (uint8_t i = 0; i < REMINDER_COUNT && scrollBreaks == breaks; i++) {
    Reminder reminder;
    copyFromFlash(&reminder, &REMINDERS[i], sizeof(reminder));
    uint8_t days = daysToReminder(reminder, today);
    if (days == 0) continue;
    scrollReminder(reminder, days);
    scrolled = true;
  }
  return scrolled;
}

#if ENABLE_SUN_TIMES
/**
 * Scrolls today's sunrise and sunset, for example "SUNRISE 06:29 SUNSET 17:52".
 * @return false when there is no position yet
 */
bool scrollSunTimes() {
  const SunTimes* sun = todaysSun();
  if (!sun) return false;
  char message[28];
  formatSunTimes(message, sizeof(message), *sun, is24Hour);
  scrollText(message);
  return true;
}
#else
bool scrollSunTimes() { return false; }
#endif

/**
 * Called every DATE_DISPLAY_INTERVAL_MS: the date and today's reminders, then one of
 * these in turn: the moon phase, sunrise and sunset, the satellites in view or the
 * countdowns. Stops when an alarm or a reminder starts, so it shows at once.
 */
void scrollDateAndInfo() {
  uint8_t breaks = scrollBreaks;
  updateLocalTime();
  scrollDate();
  if (scrollBreaks != breaks) return;
  scrollTodaysReminders();
  if (scrollBreaks != breaks) return;

  // 0 the moon, 1 sunrise and sunset, 2 the satellites, 3 the countdowns. A turn with
  // nothing to show passes to the next one. The moon and the satellites always show,
  // so this ends within 4 tries.
  static uint8_t turn = 3;  // the first turn is the moon
  for (uint8_t tries = 0; tries < 4; tries++) {
    turn = (turn + 1) % 4;
    if (turn == 0) {
      scrollMoonPhase();
      return;
    }
    if (turn == 1 && scrollSunTimes()) return;
    if (turn == 2) {
      scrollSatsSeen();
      return;
    }
    if (turn == 3 && scrollCountdowns()) return;
  }
}

// ============================================================================
// ALARMS, CHIME, BUTTON AND BUZZER
// ============================================================================

/** Prints a line on the serial monitor when debug is on. */
void debugLine(const __FlashStringHelper* text) {
  #if ENABLE_SERIAL_DEBUG
  Serial.println(text);
  #else
  (void)text;
  #endif
}

/**
 * Reads the day each alarm was last stopped and each reminder last cleared, so a
 * restart does not ring or show them again. A blank EEPROM reads NO_DAY.
 */
void loadEventDays() {
  #if HAS_WIFI
  for (uint8_t i = 0; i < ALARM_COUNT; i++) alarmStates[i].doneDay = settings.alarmDoneDays[i];
  for (uint8_t i = 0; i < REMINDER_COUNT; i++) reminderClearedDays[i] = settings.reminderClearedDays[i];
  #else
  for (uint8_t i = 0; i < ALARM_COUNT; i++) {
    EEPROM.get(EEPROM_ALARM_DONE_ADDR + 2 * i, alarmStates[i].doneDay);
  }
  for (uint8_t i = 0; i < REMINDER_COUNT; i++) {
    EEPROM.get(EEPROM_REMINDER_CLEARED_ADDR + 2 * i, reminderClearedDays[i]);
  }
  #endif
}

/**
 * Saves the days of loadEventDays(). Called only when one changed. Saved at once, so
 * a power cut right after does not ring or show it again.
 */
void saveEventDays() {
  if (testTime) return;  // a stop or clear under a test time must not hide the real one on that day
  #if HAS_WIFI
  for (uint8_t i = 0; i < ALARM_COUNT; i++) settings.alarmDoneDays[i] = alarmStates[i].doneDay;
  for (uint8_t i = 0; i < REMINDER_COUNT; i++) settings.reminderClearedDays[i] = reminderClearedDays[i];
  saveSettings();
  #else
  for (uint8_t i = 0; i < ALARM_COUNT; i++) {
    EEPROM.put(EEPROM_ALARM_DONE_ADDR + 2 * i, alarmStates[i].doneDay);
  }
  for (uint8_t i = 0; i < REMINDER_COUNT; i++) {
    EEPROM.put(EEPROM_REMINDER_CLEARED_ADDR + 2 * i, reminderClearedDays[i]);
  }
  storageCommit();
  #endif
}

/** Scrolls when a snoozed alarm rings again, for example "SNOOZE 06:39". */
void scrollSnoozeTime() {
  DateTimeParts at = dateTimeFromSeconds(localSecondsNow() + events.snoozeLeftMs(millis()) / 1000);
  TimeDigits digits = toDigits(at.hour, at.minute, 0, is24Hour);
  char message[16];
  snprintf_P(message, sizeof(message), PSTR("SNOOZE %c%c:%c%c"),
             digits.hourTens, digits.hourOnes, digits.minTens, digits.minOnes);
  scrollText(message);
}

#if ENABLE_SERIAL_DEBUG
/**
 * Runs one test command from the serial monitor (see config.h): sets a test time in
 * local time, or goes back to the GPS time.
 * @return false if the line is not a command
 */
bool runClockCommand(const char* line) {
  ClockCommand command;
  if (!parseClockCommand(line, &command)) return false;

  // Each command starts with no alarm ringing or done and no reminder cleared, so a test
  // time always rings and beeps. 'g' then reads the saved days back.
  for (uint8_t i = 0; i < ALARM_COUNT; i++) alarmStates[i] = AlarmState();
  for (uint8_t i = 0; i < REMINDER_COUNT; i++) reminderClearedDays[i] = NO_DAY;
  reminders.timeJumped();

  if (command.type == 'g') {
    testTime = false;
    ownClock.clear();  // the next GPS sentence sets it
    #if HAS_WIFI
    netSyncNow();      // or NTP, without GPS time
    #endif
    loadEventDays();
    debugLine(F("BACK TO GPS TIME"));
    return true;
  }

  // Start from the clock's local time, or from 1 January of MIN_VALID_GPS_YEAR without one
  uint32_t local = timeValid ? localSecondsNow() : secondsSince2000(MIN_VALID_GPS_YEAR, 1, 1, 0, 0, 0);
  uint32_t secondOfDay = local % 86400UL;
  if (command.type == 't') {
    local = local - secondOfDay + command.hour * 3600UL + command.minute * 60UL + command.second;
  } else {
    local = secondsSince2000(command.year, command.month, command.day, 0, 0, 0) + secondOfDay;
  }
  testTime = true;
  ownClock.set(utcFromLocal(local), millis(), 0);  // no time limit
  events.timeJumped();  // alarms passed by the jump do not ring, as after a start
  debugLine(F("TEST TIME SET"));
  return true;
}

/** Reads the serial monitor and runs a command at each line end. */
void readSerialCommand() {
  static char line[16];  // the longest command, "d 2026-12-07", is 12 characters
  static uint8_t length = 0;
  static bool tooLong = false;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') {
      if (length < sizeof(line) - 1) line[length++] = c;
      else tooLong = true;
      continue;
    }
    line[length] = '\0';
    if (length > 0 && (tooLong || !runClockCommand(line))) {
      debugLine(F("COMMANDS: t HH:MM:SS, d YYYY-MM-DD, g"));
    }
    length = 0;
    tooLong = false;
  }
}
#endif

/**
 * Runs everything that must not wait for a scroll to end: the own clock, the position,
 * the light sensor, the button, the alarms, the reminders, the chime and the buzzer.
 * Called from waitMs() about every millisecond.
 * A press that needs a scroll is left in pendingAction for loop().
 */
void serviceEvents() {
  uint32_t now = millis();

  syncClockFromGps();
  #if HAS_WIFI
  netUpdate(now, gpsHasTime());
  syncClockFromNtp();
  if (settingsDirty && now - settingsChangedMs >= SETTINGS_SAVE_DELAY_MS) saveSettings();
  #endif
  timeValid = ownClock.update(now);
  #if USE_SUN
  updatePosition();
  #endif
  #if BRIGHTNESS_MODE == BRIGHTNESS_LDR
  readLightSensor(now);
  #endif

  #if ENABLE_SERIAL_DEBUG
  readSerialCommand();
  #endif

  ButtonEvent press = button.update(digitalRead(PIN_BUTTON) == LOW, now);

  static uint32_t lastCheckMs = 0;
  uint8_t happened = 0;
  bool reminderDue = false;
  if (now - lastCheckMs >= EVENT_CHECK_MS) {
    lastCheckMs = now;
    uint32_t local = localSecondsNow();
    happened = events.update(timeValid, local, now);
    if (REMINDER_COUNT > 0) reminderDue = reminders.update(timeValid, local);  // no reminder code without reminders
  }
  if (happened & EVENT_ALARM_STARTED) {
    debugLine(F("ALARM RINGS"));
    scrollBreaks++;
  }
  if (reminderDue) {
    debugLine(F("REMINDER"));
    reminderScrollDue = true;
    scrollBreaks++;
  }
  if (happened & EVENT_ALARM_DONE) {
    debugLine(F("ALARM STOPPED BY ITSELF"));
    saveEventDays();
  }

  EventState state;
  state.alarmRinging = events.ringing();
  state.alarmSnoozed = events.snoozed();
  state.reminderDue = reminderDue;
  state.remindersToday = REMINDER_COUNT > 0 && reminders.showing() != 0;
  state.chimeDue = happened & EVENT_CHIME;
  state.hasWifi = HAS_WIFI;
  RuleResult rules = rulesFor(state, press);

  if (rules.holdSound != SOUND_NONE) {
    sound.play(rules.holdSound, now);
  } else if (rules.playChime) {
    debugLine(F("CHIME"));
    sound.play(SOUND_CHIME, now);
  }

  switch (rules.action) {
    case ACTION_SNOOZE_ALARM:
      events.snooze(now);
      debugLine(F("ALARM SNOOZED"));
      break;
    case ACTION_STOP_ALARM:
      if (events.stop()) saveEventDays();
      debugLine(F("ALARM STOPPED"));
      break;
    case ACTION_CLEAR_REMINDERS:
      if (REMINDER_COUNT > 0 && reminders.clear()) saveEventDays();
      reminderScrollDue = false;
      scrollBreaks++;  // stops the reminder scroll
      debugLine(F("REMINDERS CLEARED"));
      break;
    case ACTION_SHOW_SNOOZE:
    case ACTION_SCROLL_INFO:
      pendingAction = rules.action;
      break;
    #if HAS_WIFI
    case ACTION_SHOW_ADDRESS:
      netWake(now);
      pendingAction = rules.action;
      break;
    case ACTION_OPEN_HOTSPOT:
      netOpenHotspot(now);
      debugLine(F("HOTSPOT ASKED"));
      break;
    #endif
    default:
      break;
  }

  // The alarm sound plays while an alarm rings, and pauses while the button is down
  bool alarmSound = events.ringing() && !button.isDown();
  if (alarmSound && sound.sound() == SOUND_NONE) {
    sound.play(SOUND_ALARM, now);
  } else if (!alarmSound && sound.sound() == SOUND_ALARM) {
    sound.stop();
  }

  if (sound.update(now)) buzzerTone(sound.frequency());
}

// ============================================================================
// 12 / 24 HOUR SWITCH (Nano; the Wi-Fi boards use the setup page)
// ============================================================================

#if !HAS_WIFI
/** Switches between 12 and 24 hour format, saves it in EEPROM and scrolls the new format. */
void toggleTimeFormat() {
  is24Hour = !is24Hour;
  EEPROM.write(EEPROM_TIME_FORMAT_ADDR, is24Hour ? 1 : 0);
  storageCommit();
  scrollText(is24Hour ? F("24H FORMAT") : F("12H FORMAT"));
}

/**
 * Switches the time format after POWER_CYCLE_THRESHOLD starts in a row were cut short.
 *
 * Each start adds 1 to a counter in EEPROM. setup() sets it back to 0 after the welcome
 * message, so only starts where the power was cut before that count.
 */
void checkPowerCycles() {
  uint32_t cycleCount = 0;
  EEPROM.get(EEPROM_POWER_CYCLE_ADDR, cycleCount);
  cycleCount = nextBootCount(cycleCount, POWER_CYCLE_THRESHOLD);  // a blank EEPROM counts as 0

  if (cycleCount > POWER_CYCLE_THRESHOLD) {
    // Reset first, so a power cut during the message below does not switch it back
    EEPROM.put(EEPROM_POWER_CYCLE_ADDR, (uint32_t)0);
    storageCommit();
    toggleTimeFormat();
  } else {
    EEPROM.put(EEPROM_POWER_CYCLE_ADDR, cycleCount);
    storageCommit();
  }
}
#endif

#if HAS_WIFI
/**
 * Scrolls the Wi-Fi texts: the hotspot name and password when it opens, the address
 * after joining, the answer to the 5 second hold, and the new time format from the
 * setup page. They wait while an alarm rings.
 * @return true when something scrolled
 */
bool scrollWifiTexts(PressAction action) {
  if (events.ringing()) return false;
  bool scrolled = false;
  char text[72];
  if (action == ACTION_SHOW_ADDRESS) {
    netStatusText(text, sizeof(text));
    scrollText(text);
    scrolled = true;
  }
  if (netTakeScroll(text, sizeof(text))) {
    scrollText(text);
    scrolled = true;
  }
  if (formatScrollDue) {
    formatScrollDue = false;
    scrollText(is24Hour ? F("24H FORMAT") : F("12H FORMAT"));
    scrolled = true;
  }
  return scrolled;
}
#endif

// ============================================================================
// SETUP AND LOOP
// ============================================================================

void setup() {
  #if ENABLE_SERIAL_DEBUG
  Serial.begin(115200);
  #endif
  gpsBegin();
  storageBegin();
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  buzzerBegin();
  ldrBegin();
  #if HAS_WIFI
  if (ENABLE_POWER_SAVING) cpuSlow();
  loadSettings();
  #endif
  loadEventDays();
  #if USE_SUN
  loadPosition();
  #endif

  spiBegin();
  ledMatrix.begin();
  ledMatrix.setIntensity(LED_BRIGHTNESS_LOW);
  ledMatrix.setTextWrap(false);  // letters slide in at the right edge instead of jumping to a new line
  for (int module = 0; module < MATRIX_MODULES; module++) {
    ledMatrix.setRotation(module, 1);  // each 8x8 module is turned 90 degrees clockwise
  }

  is24Hour = EEPROM.read(EEPROM_TIME_FORMAT_ADDR) == 1;
  #if HAS_WIFI
  netBegin(&settings, timeFormatIs24Hour, setupSaved);
  #else
  checkPowerCycles();
  #endif

  // Start up animation: random pixels light up. It also gives time to cut the power
  // again for the 12/24 hour switch.
  seedRandom();
  for (int i = 0; i < ledMatrix.width() * ledMatrix.height(); i++) {
    ledMatrix.drawPixel(random(ledMatrix.width()), random(ledMatrix.height()), HIGH);
    ledMatrix.write();
    waitMs(5);
  }

  scrollText(F(WELCOME_MESSAGE));
  #if !HAS_WIFI
  EEPROM.put(EEPROM_POWER_CYCLE_ADDR, (uint32_t)0);  // this start was not cut short
  storageCommit();
  #endif
}

void loop() {
  readGps();
  serviceEvents();

  #if ENABLE_SERIAL_DEBUG
  static unsigned long lastStatusMs = 0;
  if (millis() - lastStatusMs >= GPS_STATUS_INTERVAL_MS) {
    lastStatusMs = millis();
    printGpsStatus();
  }
  #endif

  // A press while the clock has no time is dropped: there is no date to show
  PressAction action = pendingAction;
  pendingAction = ACTION_NONE;

  #if HAS_WIFI
  bool wifiScrolled = scrollWifiTexts(action);
  #endif

  if (timeValid) {
    // A reminder at its time beeps and scrolls. It waits while an alarm rings.
    if (reminderScrollDue && !events.ringing()) {
      reminderScrollDue = false;
      sound.play(SOUND_REMINDER, millis());
      scrollTodaysReminders();
    }
    if (action == ACTION_SCROLL_INFO) scrollDateAndInfo();
    if (action == ACTION_SHOW_SNOOZE) scrollSnoozeTime();

    static unsigned long lastClockMs = 0;
    if (millis() - lastClockMs >= CLOCK_REFRESH_MS) {
      lastClockMs = millis();
      if (events.ringing()) drawRingingClock();
      else drawClock();
    }

    // The info scroll waits while an alarm rings
    static unsigned long lastDateMs = 0;
    if (millis() - lastDateMs >= DATE_DISPLAY_INTERVAL_MS && !events.ringing()) {
      lastDateMs = millis();
      scrollDateAndInfo();
    }
  } else if (gpsSendingData()) {
    // The GPS works but has no time yet
    scrollWaitingForTime();
  #if HAS_WIFI
  } else if (netHotspotOpen()) {
    // No time and the hotspot is open: how to set the clock up helps most
    if (!wifiScrolled) {
      char text[72];
      netHotspotText(text, sizeof(text));
      scrollText(text);
    }
  #endif
  } else {
    // The GPS sends nothing useful: wiring, power or baud rate problem
    scrollText(F(NO_GPS_DATA_MESSAGE));
  }
}
