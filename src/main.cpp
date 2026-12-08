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
 * - Alarms from config.h, or from the web UI on the Wi-Fi boards. The time blinks and the buzzer sounds. A short press of
 *   the button snoozes, a 2 second hold stops it for the day. A short press with
 *   no alarm scrolls the date now.
 * - Reminders from config.h, or from the web UI on the Wi-Fi boards: a beep and a scroll at their time. Then they scroll with
 *   the date until a short press clears them or the day ends.
 * - An hourly chime, off by default.
 * - 12 or 24 hour format. Nano: cut the power during the start up animation 5 times in
 *   a row, and the next start switches the format. Wi-Fi boards: the setup page or the web UI.
 * - Wi-Fi boards (ESP32, D1 mini): a setup hotspot to pick the Wi-Fi, the time from the
 *   internet (NTP) while the GPS gives none, and a time zone rule with daylight saving.
 *   A 5 second hold scrolls the address and the web PIN, a 10 second hold opens the
 *   hotspot. The Wi-Fi code is in WifiNet.cpp.
 * - Wi-Fi boards: a web UI on the home network (WebUi.cpp) with the live matrix, the
 *   settings, the alarms, the reminders, a message to scroll, the Wi-Fi network, the time
 *   from the phone and the PIN. Its settings replace the config.h values below; config.h
 *   gives their first values.
 *
 * Settings are in config.h, pins in board.h, and the logic that needs no hardware
 * (date maths, moon, sun, light sensor, text, alarms, reminders, the message, button, sounds,
 * the rule table, Wi-Fi rules, saved settings, time zones) in lib/ClockLogic.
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
#include <Message.h>
#include <Sun.h>
#include <LightSensor.h>
#include <FlashTables.h>
#include <Settings.h>
#include <TimeZone.h>
#include <WifiJoin.h>
#include <WebForm.h>
#include <WebJson.h>

#include "config.h"
#include "board.h"
#include "WifiNet.h"
#include "Firmware.h"
#include "HaClient.h"
#include "ImprovSerial.h"
#include "ClockApi.h"

// ============================================================================
// FIXED VALUES (the settings are in config.h)
// ============================================================================

const int MATRIX_MODULES = 4;                   // 8x8 modules in one row: 32x8 pixels
static_assert(MATRIX_MODULES <= MAX72XX_MAX_DISPLAYS, "Max72xxPanel has buffers for MAX72XX_MAX_DISPLAYS");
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

// The sun and light sensor code is left out when nothing uses it. The Wi-Fi boards
// always have both, because the brightness mode can change in the web UI.
#define USE_SUN (ENABLE_SUN_TIMES || BRIGHTNESS_MODE == BRIGHTNESS_SUN || HAS_WIFI)
#define USE_LDR (BRIGHTNESS_MODE == BRIGHTNESS_LDR || HAS_WIFI)

// Alarms from config.h. On the Wi-Fi boards these are only the first list: after that
// the web UI keeps the list in the settings.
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

constexpr EventTimes EVENT_TIMES = { ALARM_SNOOZE_MS, ALARM_AUTO_STOP_MS, ALARM_MISSED_MINUTES * 60UL };

// ============================================================================
// GLOBAL STATE
// ============================================================================

static TinyGPSPlus gps;  // Parses the NMEA sentences from the GPS

// Satellites in view: field 3 of the GSV sentence of each satellite system.
// The NEO-6M sends GPGSV. Many clones also send BeiDou (BDGSV). For a GLONASS
// module add "GLGSV" here and in countSatsInView().
static TinyGPSCustom satsInViewGps(gps, "GPGSV", 3);
static TinyGPSCustom satsInViewBeidou(gps, "BDGSV", 3);

static Max72xxPanel ledMatrix(PIN_MATRIX_CS, MATRIX_MODULES, 1);  // setup() sets the CS pin in use

static OwnClock ownClock;         // The GPS time plus the time since then
static bool timeValid = false;    // The clock has the time: from the GPS in the last hour, or a test time
static bool testTime = false;     // A test time from the serial monitor is set, and the GPS does not change it
static uint32_t utcSeconds;       // Current UTC time, in seconds from 2000-01-01
static DateTimeParts localTime;   // Current local time, split into year, month, day, hour and so on
static bool is24Hour = false;
static bool colonOn = false;
static unsigned long lastGoodSentenceMs = 0;  // When the last GPS sentence with a good checksum arrived
static TimeDigits shownDigits;                // The digits on the screen now. A space means "draw it again".

#if HAS_WIFI
// The alarms of the settings, with no days for one switched off (useEventLists())
static AlarmSetting activeAlarms[MAX_ALARMS];
static AlarmState alarmStates[MAX_ALARMS];
static TimedEvents events(activeAlarms, alarmStates, 0, EVENT_TIMES, ENABLE_HOURLY_CHIME, NIGHT_START_HOUR, NIGHT_END_HOUR);
#else
static AlarmState alarmStates[ALARM_COUNT > 0 ? ALARM_COUNT : 1];
static TimedEvents events(ALARMS, alarmStates, ALARM_COUNT, EVENT_TIMES, ENABLE_HOURLY_CHIME,
                   NIGHT_START_HOUR, NIGHT_END_HOUR);
#endif
static Button button;
static SoundPlayer sound;
static PressAction pendingAction = ACTION_NONE;  // A press that needs a scroll; loop() does it

#if HAS_WIFI
static uint16_t reminderClearedDays[MAX_REMINDERS];
static Reminders reminders(nullptr, reminderClearedDays, 0, ALARM_MISSED_MINUTES * 60UL);  // the table comes from the settings
#else
static uint16_t reminderClearedDays[REMINDER_COUNT > 0 ? REMINDER_COUNT : 1];
static Reminders reminders(REMINDERS, reminderClearedDays, REMINDER_COUNT, ALARM_MISSED_MINUTES * 60UL);
#endif
static bool reminderScrollDue = false;  // A reminder reached its time: loop() beeps and scrolls it

#if USE_SUN
struct Position {
  float latitude;
  float longitude;
};
static Position savedPosition = { NAN, NAN };  // The saved GPS position. NAN until the GPS had a fix once
static uint16_t sunDay = NO_DAY;       // The local day of sunToday. NO_DAY: work it out again
static SunTimes sunToday;
#endif

#if USE_LDR
static LightSensor lightSensor(LDR_DARK, LDR_BRIGHT, LED_BRIGHTNESS_LOW, LED_BRIGHTNESS_HIGH);
static uint8_t lightLevel = LED_BRIGHTNESS_LOW;  // The brightness from the light sensor
#endif
static uint8_t matrixBrightness = LED_BRIGHTNESS_LOW;  // The brightness the matrix shows now

// Goes up when an alarm or a reminder starts, or the reminders are cleared. A scroll
// stops when it changes.
static uint8_t scrollBreaks = 0;

#if HAS_WIFI
static Settings settings;                 // everything the Wi-Fi boards save, except the time format
static bool settingsDirty = false;        // a change waits for SETTINGS_SAVE_DELAY_MS
static uint32_t settingsChangedMs = 0;
static bool formatScrollDue = false;      // the setup page changed 12/24 hour: loop() scrolls the new format
static bool gpsTimeFresh = false;         // the GPS set the clock in the last GPS_TIME_FRESH_MS
static uint32_t lastGpsTimeMs = 0;        // when the GPS last set the clock
static bool ntpTimeSeen = false;          // NTP set the clock at least once, for the serial monitor
static uint8_t timeSource = TIME_FROM_NONE;  // where the own clock got its time, for the web UI
static uint32_t timeSetMs = 0;               // when
static Message message;                   // the message from the web UI
static bool messageScrolling = false;     // its scroll is on the matrix now
#endif

// The values the web UI changes on the Wi-Fi boards. The Nano has the config.h values.
#if HAS_WIFI
static inline uint8_t alarmCount() { return settings.alarmCount; }
static inline uint8_t reminderCount() { return settings.reminderCount; }
static inline const Reminder* reminderTable() { return settings.reminders; }
static inline bool messageShowing() { return message.showing(); }
static inline uint8_t dayBrightness() { return settings.dayBrightness; }
static inline uint8_t nightBrightness() { return settings.nightBrightness; }
static inline uint8_t brightnessMode() { return settings.brightnessMode; }
static inline uint8_t nightStartHour() { return settings.nightStartHour; }
static inline uint8_t nightEndHour() { return settings.nightEndHour; }
static inline uint32_t infoEveryMs() { return settings.infoEverySeconds * 1000UL; }
#else
static constexpr uint8_t alarmCount() { return ALARM_COUNT; }
static constexpr uint8_t reminderCount() { return REMINDER_COUNT; }
static inline const Reminder* reminderTable() { return REMINDERS; }
static constexpr bool messageShowing() { return false; }
static inline uint8_t dayBrightness() { return LED_BRIGHTNESS_HIGH; }
static inline uint8_t nightBrightness() { return LED_BRIGHTNESS_LOW; }
static inline uint8_t brightnessMode() { return BRIGHTNESS_MODE; }
static inline uint8_t nightStartHour() { return NIGHT_START_HOUR; }
static inline uint8_t nightEndHour() { return NIGHT_END_HOUR; }
static inline uint32_t infoEveryMs() { return DATE_DISPLAY_INTERVAL_MS; }
#endif

// ============================================================================
// GPS
// ============================================================================

/**
 * Feeds all waiting GPS characters to the parser.
 * At 9600 baud about 1 character arrives every millisecond. The Nano's software
 * serial buffer holds 63, so call this at least every 50 ms, also inside animations.
 */
static void readGps() {
  while (gpsSerial().available()) {
    // encode() returns true when a sentence ends with a good checksum
    if (gps.encode(gpsSerial().read())) {
      lastGoodSentenceMs = millis();
    }
  }
}

static void serviceEvents();

/**
 * Waits like delay(), but keeps reading the GPS and runs serviceEvents(), so no
 * characters are lost and the alarms, the button and the buzzer keep going.
 * It ends early when scrollBreaks changes, so a scroll can stop for an alarm or a reminder.
 * delay(1), not yield(), so lower priority tasks (the ESP32 idle task) also run
 * during a long scroll.
 */
static void waitMs(unsigned long ms) {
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
static void syncClockFromGps() {
  if (testTime || !gps.date.isUpdated()) return;
  uint16_t year = gps.date.year();  // reading it clears isUpdated()
  if (!gps.date.isValid() || !gps.time.isValid() || year < MIN_VALID_GPS_YEAR) return;
  uint32_t seconds = secondsSince2000(year, gps.date.month(), gps.date.day(),
                                      gps.time.hour(), gps.time.minute(), gps.time.second());
  ownClock.set(seconds, millis(), CLOCK_HOLDOVER_MS);
  #if HAS_WIFI
  gpsTimeFresh = true;
  lastGpsTimeMs = millis();
  timeSource = TIME_FROM_GPS;
  timeSetMs = lastGpsTimeMs;
  netGpsTime(seconds, lastGpsTimeMs);
  #endif
}

#if HAS_WIFI
/**
 * True while the GPS gives the time. Then NTP is stopped. The flag clears once the time
 * is old, so the millis() wrap after 49.7 days cannot make an old time look new.
 */
static bool gpsHasTime() {
  if (gpsTimeFresh && millis() - lastGpsTimeMs >= GPS_TIME_FRESH_MS) gpsTimeFresh = false;
  return gpsTimeFresh;
}

/**
 * Sets the own clock from NTP, while the GPS gives no time. NTP runs every 30
 * minutes, so the clock stays valid for as long as the network works.
 */
static void syncClockFromNtp() {
  uint32_t seconds, secondStartMs;
  if (!netTakeNtpTime(&seconds, &secondStartMs) || testTime || gpsHasTime()) return;
  ownClock.set(seconds, secondStartMs, NTP_HOLDOVER_MS);
  ntpTimeSeen = true;
  timeSource = TIME_FROM_NTP;
  timeSetMs = millis();
}
#endif

/**
 * True if sentences with a good checksum arrived in the last GPS_NO_DATA_TIMEOUT_MS.
 * Noise or a wrong baud rate gives bad checksums, so that counts as no data.
 */
static bool gpsSendingData() {
  return gps.passedChecksum() > 0 && millis() - lastGoodSentenceMs < GPS_NO_DATA_TIMEOUT_MS;
}

/**
 * Satellites in view over all systems. Each system sends its own GSV sentence.
 * Counts older than SATS_IN_VIEW_MAX_AGE_MS are skipped, for example a system the
 * GPS stopped reporting.
 */
static int countSatsInView() {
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
 * chars stays at 0: nothing arrives. Check the wire from GPS TX to the GPS pin, and the GPS power.
 * bad keeps going up: the GPS sends at another baud rate than GPS_BAUD.
 * sats is the satellites used for a position fix. Indoors it is often 0, and that is fine.
 * In BRIGHTNESS_LDR mode the line ends with the light sensor reading, for LDR_DARK and LDR_BRIGHT.
 * On the Wi-Fi boards it also shows the Wi-Fi state and where the time comes from: gps, ntp,
 * test or none.
 */
static void printGpsStatus() {
  Serial.print(F("GPS chars="));
  Serial.print(gps.charsProcessed());
  Serial.print(F(" ok="));
  Serial.print(gps.passedChecksum());
  Serial.print(F(" bad="));
  Serial.print(gps.failedChecksum());
  Serial.print(F(" sats="));
  Serial.print(gps.satellites.isValid() ? gps.satellites.value() : 0);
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
#if ENABLE_SERIAL_DEBUG && HAS_WIFI
/**
 * Prints a scroll text to the serial log with the digits after "PIN" and "PASSWORD"
 * as stars, so a log pasted into an issue does not give away the web PIN or the
 * hotspot password.
 */
static void printScrollText(const char* text) {
  const char* p = text;
  while (*p) {
    const char* digits = nullptr;
    if (p == text || p[-1] == ' ') {
      if (strncmp(p, "PIN ", 4) == 0) digits = p + 4;
      else if (strncmp(p, "PASSWORD ", 9) == 0) digits = p + 9;
    }
    if (digits) {
      Serial.write(p, digits - p);
      for (p = digits; *p >= '0' && *p <= '9'; p++) Serial.write('*');
    } else {
      Serial.write(*p++);
    }
  }
  Serial.println();
}
#endif

static void scrollTextAndIcon(const char* text, bool textInFlash, uint8_t* icon) {
  const __FlashStringHelper* flashText = reinterpret_cast<const __FlashStringHelper*>(text);

  #if ENABLE_SERIAL_DEBUG
  if (textInFlash) Serial.println(flashText);
  #if HAS_WIFI
  else printScrollText(text);
  #else
  else Serial.println(text);
  #endif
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

/** Scrolls a text that is in RAM, for example one made with formatDate(). */
static void scrollText(const char* text) {
  scrollTextAndIcon(text, false, nullptr);
}

/** Scrolls a text that is in flash, for example scrollText(F("HELLO")). */
static void scrollText(const __FlashStringHelper* text) {
  scrollTextAndIcon(reinterpret_cast<const char*>(text), true, nullptr);
}

/**
 * Scrolls while the GPS sends data but has no time yet, for example
 * "WAITING FOR GPS TIME  11 SATS SEEN". If it stays at 0, move the antenna closer to a window.
 */
static void scrollWaitingForTime() {
  char text[40];
  formatWaitingForTime(text, sizeof(text), countSatsInView());
  scrollText(text);
}

// ============================================================================
// TIME
// ============================================================================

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
/** UTC from a local time, for the test commands. */
static uint32_t utcFromLocal(uint32_t local) {
  #if HAS_WIFI
  // The offset at about that moment, then again at the moment it gives
  return local - zoneOffsetSeconds(local - zoneOffsetSeconds(local));
  #else
  return local - UTC_OFFSET_SECONDS;
  #endif
}
#endif

/** Local time in seconds from 2000-01-01, from the own clock. */
static uint32_t localSecondsNow() {
  return ownClock.seconds() + utcOffsetSeconds(ownClock.seconds());
}

/** Turns the own clock (UTC) into utcSeconds and localTime. */
static void updateLocalTime() {
  utcSeconds = ownClock.seconds();
  localTime = dateTimeFromSeconds(utcSeconds + utcOffsetSeconds(utcSeconds));
}

// ============================================================================
// SETTINGS (Wi-Fi boards)
// ============================================================================

#if HAS_WIFI
/**
 * Reads the settings struct. Blank bytes give the defaults, and an older, shorter struct
 * keeps its fields. The defaults of the web UI settings are the config.h values.
 */
static void loadSettings() {
  Settings defaults;
  settingsDefaults(&defaults);
  strlcpy(defaults.zoneRule, TIME_ZONE, ZONE_RULE_SIZE);
  defaults.dayBrightness = LED_BRIGHTNESS_HIGH;
  defaults.nightBrightness = LED_BRIGHTNESS_LOW;
  defaults.brightnessMode = BRIGHTNESS_MODE;
  defaults.nightStartHour = NIGHT_START_HOUR;
  defaults.nightEndHour = NIGHT_END_HOUR;
  defaults.hourlyChime = ENABLE_HOURLY_CHIME;
  defaults.powerSaving = ENABLE_POWER_SAVING;
  defaults.infoEverySeconds = DATE_DISPLAY_INTERVAL_MS / 1000;
  fontSafeText(defaults.welcomeText, WELCOME_TEXT_SIZE, WELCOME_MESSAGE);
  defaults.alarmCount = ALARM_COUNT;
  for (uint8_t i = 0; i < ALARM_COUNT; i++) defaults.alarms[i] = ALARMS[i];
  defaults.reminderCount = REMINDER_COUNT;
  for (uint8_t i = 0; i < REMINDER_COUNT; i++) defaults.reminders[i] = REMINDERS[i];

  uint8_t bytes[STORAGE_SIZE - EEPROM_SETTINGS_ADDR];
  for (size_t i = 0; i < sizeof(bytes); i++) bytes[i] = EEPROM.read(EEPROM_SETTINGS_ADDR + i);
  settingsFromBytes(bytes, sizeof(bytes), defaults, &settings);
}

/**
 * Writes the settings. EEPROM.write() marks a byte as changed only when it differs,
 * and the commit writes the flash only when one did. (EEPROM.put() on the ESP32 marks
 * every byte as changed.)
 */
static void saveSettings() {
  settingsDirty = false;
  settingsStamp(&settings);
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&settings);
  for (size_t i = 0; i < sizeof(Settings); i++) EEPROM.write(EEPROM_SETTINGS_ADDR + i, bytes[i]);
  storageCommit();
}

/** Saves SETTINGS_SAVE_DELAY_MS after the last change. */
static void settingsChanged() {
  settingsDirty = true;
  settingsChangedMs = millis();
}

bool clockIs24Hour() {
  return is24Hour;
}

/** Gives the alarm and reminder lists of the settings to the event code. */
static void useEventLists() {
  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    activeAlarms[i] = settings.alarms[i];
    if (activeAlarms[i].days & ALARM_OFF) activeAlarms[i].days = 0;  // switched off: never due
  }
  events.setCount(settings.alarmCount);
  reminders.setTable(settings.reminders, settings.reminderCount);
}

void clockSaveSettingsNow() {
  if (settingsDirty) saveSettings();
}
#endif

// ============================================================================
// POSITION, SUN AND BRIGHTNESS
// ============================================================================

#if USE_SUN
/** Reads the saved position. A blank EEPROM reads as NAN, which means no position yet. */
static void loadPosition() {
  #if HAS_WIFI
  savedPosition = { settings.latitude, settings.longitude };
  #else
  EEPROM.get(EEPROM_POSITION_ADDR, savedPosition);
  #endif
}

/**
 * Saves the GPS position the first time the GPS has a fix, and again when it moves
 * more than 1 km. Indoors with no fix, the sun times use the saved one. Saving only
 * on a real move keeps the EEPROM writes rare.
 */
static void updatePosition() {
  if (!gps.location.isUpdated()) return;
  float latitude = gps.location.lat();  // reading it clears isUpdated()
  float longitude = gps.location.lng();
  if (!gps.location.isValid() || !validPosition(latitude, longitude)) return;
  if (validPosition(savedPosition.latitude, savedPosition.longitude) &&
      !movedOver1Km(savedPosition.latitude, savedPosition.longitude, latitude, longitude)) return;

  savedPosition = { latitude, longitude };
  #if HAS_WIFI
  settings.latitude = latitude;
  settings.longitude = longitude;
  settingsChanged();
  #else
  EEPROM.put(EEPROM_POSITION_ADDR, savedPosition);
  storageCommit();
  #endif
  sunDay = NO_DAY;  // the sun times change with the place
  debugLine(F("POSITION SAVED"));
}

/** Today's sunrise and sunset, worked out once a day. nullptr until there is a position. */
static const SunTimes* todaysSun() {
  if (!validPosition(savedPosition.latitude, savedPosition.longitude)) return nullptr;
  uint16_t today = localSecondsNow() / 86400UL;
  if (today != sunDay) {
    #if HAS_WIFI
    // The offset at noon, so a daylight saving change in the night does not move the day's times
    long offset = zoneOffsetSeconds(utcFromLocal(today * 86400UL + 43200UL));
    #else
    long offset = UTC_OFFSET_SECONDS;
    #endif
    sunToday = sunTimes(today, savedPosition.latitude, savedPosition.longitude, offset / 60);
    sunDay = today;
  }
  return &sunToday;
}
#endif

#if HAS_WIFI || BRIGHTNESS_MODE != BRIGHTNESS_LDR
/**
 * Night by BRIGHTNESS_MODE: from sunset to sunrise once there is a position, else
 * from NIGHT_START_HOUR until NIGHT_END_HOUR.
 */
static bool isNight() {
  #if HAS_WIFI || BRIGHTNESS_MODE == BRIGHTNESS_SUN
  if (brightnessMode() == BRIGHTNESS_SUN) {
    const SunTimes* sun = todaysSun();
    if (sun) return sunIsDown(*sun, localTime.hour * 60 + localTime.minute);
  }
  #endif
  return isNightHour(localTime.hour, nightStartHour(), nightEndHour());
}
#endif

/**
 * Low brightness at night and high in the day, or the light sensor's brightness in
 * BRIGHTNESS_LDR mode. A ringing alarm shows at high brightness.
 */
static void updateBrightness() {
  static int shownBrightness = -1;
  #if HAS_WIFI
  int brightness = brightnessMode() == BRIGHTNESS_LDR ? lightLevel : isNight() ? nightBrightness() : dayBrightness();
  #elif BRIGHTNESS_MODE == BRIGHTNESS_LDR
  int brightness = lightLevel;
  #else
  int brightness = isNight() ? LED_BRIGHTNESS_LOW : LED_BRIGHTNESS_HIGH;
  #endif
  if (events.ringing()) brightness = dayBrightness();
  if (brightness != shownBrightness) {
    ledMatrix.setIntensity(brightness);
    shownBrightness = brightness;
    matrixBrightness = brightness;
  }
}

#if USE_LDR
/**
 * Reads the light sensor every LDR_READ_MS and sets the brightness. Called from
 * serviceEvents(), so the brightness also follows the light during a scroll.
 */
static void readLightSensor(unsigned long now) {
  static unsigned long lastReadMs = 0;
  // Read only in the light sensor mode: on the D1 mini, frequent reads disturb the Wi-Fi
  if (brightnessMode() != BRIGHTNESS_LDR || now - lastReadMs < LDR_READ_MS) return;
  lastReadMs = now;
  lightLevel = lightSensor.update(ldrRead());
  updateBrightness();
}
#endif

// ============================================================================
// CLOCK
// ============================================================================

/** Draws the colon and, in 12 hour mode, the PM pixel in the bottom right corner. */
static void drawColonAndPm(bool colon) {
  if (!is24Hour) {
    ledMatrix.drawPixel(ledMatrix.width() - 1, ledMatrix.height() - 1, localTime.hour >= 12);
  }
  ledMatrix.fillRect(14, 3, 2, 2, colon);
}

/** Slides one digit: the old digit moves down and out while the new one comes in from the top. */
static void slideDigit(char oldDigit, char newDigit, int x) {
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
static void drawClock() {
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
    formatTimestamp(timestamp, sizeof(timestamp), localTime);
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
static void drawRingingClock() {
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
static void scrollDate() {
  char text[20];
  formatDate(text, sizeof(text), localTime.weekday, localTime.day, localTime.month, localTime.year);
  scrollText(text);
}

/** Scrolls the moon phase with the moon picture after it, for example "WAXING GIBBOUS 85%". */
static void scrollMoonPhase() {
  uint16_t phase = moonPhase(utcSeconds);
  char text[24];
  formatMoonPhase(text, sizeof(text), phase);

  uint8_t moonIcon[MOON_ICON_SIZE];  // not const, see scrollTextAndIcon()
  buildMoonIcon(phase, moonIcon);
  scrollTextAndIcon(text, false, moonIcon);
}

/**
 * Scrolls the satellites in view, for example "12 SATS SEEN". Indoors the GPS often
 * sees satellites without a position fix, so this shows the GPS is fine.
 */
static void scrollSatsSeen() {
  char text[16];
  formatSatsSeen(text, sizeof(text), countSatsInView());
  scrollText(text);
}

/** Scrolls a reminder, for example "12 DAYS TO CHRISTMAS" (see formatReminder()). */
static void scrollReminder(const Reminder& reminder, uint8_t daysLeft) {
  char text[REMINDER_MESSAGE_SIZE];
  formatReminder(text, sizeof(text), reminder, daysLeft);
  scrollText(text);
}

/**
 * Scrolls the reminders that show today. A reminder with a countdown shows as
 * "TODAY: CHRISTMAS".
 */
static void scrollTodaysReminders() {
  uint8_t breaks = scrollBreaks;
  for (uint8_t i = 0; i < reminderCount() && scrollBreaks == breaks; i++) {
    if (!(reminders.showing() & (1 << i))) continue;
    Reminder reminder;
    copyFromFlash(&reminder, &reminderTable()[i], sizeof(reminder));
    scrollReminder(reminder, 0);
  }
}

/**
 * Scrolls the countdowns that are on, for example "12 DAYS TO CHRISTMAS".
 * @return false when no countdown is on
 */
static bool scrollCountdowns() {
  uint16_t today = localSecondsNow() / 86400UL;
  uint8_t breaks = scrollBreaks;
  bool scrolled = false;
  for (uint8_t i = 0; i < reminderCount() && scrollBreaks == breaks; i++) {
    Reminder reminder;
    copyFromFlash(&reminder, &reminderTable()[i], sizeof(reminder));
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
static bool scrollSunTimes() {
  const SunTimes* sun = todaysSun();
  if (!sun) return false;
  char text[28];
  formatSunTimes(text, sizeof(text), *sun, is24Hour);
  scrollText(text);
  return true;
}
#else
static bool scrollSunTimes() { return false; }
#endif

/**
 * Called every DATE_DISPLAY_INTERVAL_MS: the date and today's reminders, then one of
 * these in turn: the moon phase, sunrise and sunset, the satellites in view or the
 * countdowns. Stops when an alarm or a reminder starts, so it shows at once.
 */
static void scrollDateAndInfo() {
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
static void loadEventDays() {
  #if HAS_WIFI
  for (uint8_t i = 0; i < MAX_ALARMS; i++) alarmStates[i].doneDay = settings.alarmDoneDays[i];
  for (uint8_t i = 0; i < MAX_REMINDERS; i++) reminderClearedDays[i] = settings.reminderClearedDays[i];
  #else
  for (uint8_t i = 0; i != ALARM_COUNT; i++) {  // != : no warning when there are none
    EEPROM.get(EEPROM_ALARM_DONE_ADDR + 2 * i, alarmStates[i].doneDay);
  }
  for (uint8_t i = 0; i != REMINDER_COUNT; i++) {
    EEPROM.get(EEPROM_REMINDER_CLEARED_ADDR + 2 * i, reminderClearedDays[i]);
  }
  #endif
}

/**
 * Saves the days of loadEventDays(). Called only when one changed. Saved at once, so
 * a power cut right after does not ring or show it again.
 */
static void saveEventDays() {
  if (testTime) return;  // a stop or clear under a test time must not hide the real one on that day
  #if HAS_WIFI
  for (uint8_t i = 0; i < MAX_ALARMS; i++) settings.alarmDoneDays[i] = alarmStates[i].doneDay;
  for (uint8_t i = 0; i < MAX_REMINDERS; i++) settings.reminderClearedDays[i] = reminderClearedDays[i];
  saveSettings();
  #else
  for (uint8_t i = 0; i != ALARM_COUNT; i++) {
    EEPROM.put(EEPROM_ALARM_DONE_ADDR + 2 * i, alarmStates[i].doneDay);
  }
  for (uint8_t i = 0; i != REMINDER_COUNT; i++) {
    EEPROM.put(EEPROM_REMINDER_CLEARED_ADDR + 2 * i, reminderClearedDays[i]);
  }
  storageCommit();
  #endif
}

/** Scrolls when a snoozed alarm rings again, for example "SNOOZE 06:39". */
static void scrollSnoozeTime() {
  DateTimeParts at = dateTimeFromSeconds(localSecondsNow() + events.snoozeLeftMs(millis()) / 1000);
  char text[16];
  formatSnooze(text, sizeof(text), at.hour, at.minute, is24Hour);
  scrollText(text);
}

#if ENABLE_SERIAL_DEBUG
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
  for (uint8_t i = 0; i < alarmCount(); i++) alarmStates[i] = AlarmState();
  for (uint8_t i = 0; i < reminderCount(); i++) reminderClearedDays[i] = NO_DAY;
  reminders.timeJumped();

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
  #if HAS_WIFI
  timeSource = TIME_FROM_TEST;
  timeSetMs = millis();
  #endif
  events.timeJumped();  // alarms passed by the jump do not ring, as after a start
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
/** Reads the serial port: the install page's Wi-Fi setup on the Wi-Fi boards, and the test commands. */
static void readSerial() {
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

#if HAS_WIFI
/** Starts the Wi-Fi, the Wi-Fi setup over USB (Improv) and Home Assistant. */
static void wifiBegin() {
  netBegin(&settings);
  improvBegin(&settings);
  haBegin(&settings, netHostName());
}

/**
 * Runs the Wi-Fi, Improv, Home Assistant, the firmware check and NTP, and saves a
 * settings change SETTINGS_SAVE_DELAY_MS after the last one.
 */
static void wifiUpdate(uint32_t now) {
  netUpdate(now, gpsHasTime());
  improvUpdate(now);
  haUpdate(now, netOnline());
  fwUpdate(now, netOnline());
  syncClockFromNtp();
  if (settingsDirty && now - settingsChangedMs >= SETTINGS_SAVE_DELAY_MS) saveSettings();
}
#else
// The Nano has no Wi-Fi
static void wifiBegin() {}
static void wifiUpdate(uint32_t) {}
#endif

/** Does what the rules made of a press. A press that needs a scroll is left in pendingAction for loop(). */
static void runPressAction(PressAction action, uint32_t now) {
  switch (action) {
    #if HAS_WIFI
    case ACTION_STOP_MESSAGE:
      clockStopMessage();
      debugLine(F("MESSAGE STOPPED"));
      break;
    #endif
    case ACTION_SNOOZE_ALARM:
      events.snooze(now);
      debugLine(F("ALARM SNOOZED"));
      break;
    case ACTION_STOP_ALARM:
      if (events.stop()) saveEventDays();
      debugLine(F("ALARM STOPPED"));
      break;
    case ACTION_CLEAR_REMINDERS:
      if (reminderCount() > 0 && reminders.clear()) saveEventDays();
      reminderScrollDue = false;
      scrollBreaks++;  // stops the reminder scroll
      debugLine(F("REMINDERS CLEARED"));
      break;
    case ACTION_SHOW_SNOOZE:
    case ACTION_SCROLL_INFO:
      pendingAction = action;
      break;
    #if HAS_WIFI
    case ACTION_SHOW_ADDRESS:
      netWake(now);
      pendingAction = action;
      break;
    case ACTION_OPEN_HOTSPOT:
      netOpenHotspot(now);
      debugLine(F("HOTSPOT ASKED"));
      break;
    #endif
    default:
      break;
  }
}

/** The alarm sound plays while an alarm rings, and pauses while the button is down. The buzzer follows the sound. */
static void updateSound(uint32_t now) {
  bool alarmSound = events.ringing() && !button.isDown();
  if (alarmSound && sound.sound() == SOUND_NONE) {
    sound.play(SOUND_ALARM, now);
  } else if (!alarmSound && sound.sound() == SOUND_ALARM) {
    sound.stop();
  }

  if (sound.update(now)) buzzerTone(sound.frequency());
}

/**
 * Runs everything that must not wait for a scroll to end: the own clock, the position,
 * the light sensor, the button, the alarms, the reminders, the chime and the buzzer.
 * Called from waitMs() about every millisecond.
 * A press that needs a scroll is left in pendingAction for loop().
 */
static void serviceEvents() {
  uint32_t now = millis();

  syncClockFromGps();
  wifiUpdate(now);
  timeValid = ownClock.update(now);
  #if USE_SUN
  updatePosition();
  #endif
  #if USE_LDR
  readLightSensor(now);
  #endif

  #if ENABLE_SERIAL_DEBUG || HAS_WIFI
  readSerial();
  #endif

  ButtonEvent press = button.update(digitalRead(buttonPin()) == LOW, now);

  static uint32_t lastCheckMs = 0;
  uint8_t happened = 0;
  bool reminderDue = false;
  if (now - lastCheckMs >= EVENT_CHECK_MS) {
    lastCheckMs = now;
    uint32_t local = localSecondsNow();
    happened = events.update(timeValid, local, now);
    // No reminder code on the Nano without reminders. The Wi-Fi boards run it with an empty
    // list too, so a reminder added later knows the time and does not beep for a time passed.
    if (HAS_WIFI || reminderCount() > 0) reminderDue = reminders.update(timeValid, local);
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
  state.remindersToday = reminderCount() > 0 && reminders.showing() != 0;
  state.messageShowing = messageShowing();
  state.chimeDue = happened & EVENT_CHIME;
  state.hasWifi = HAS_WIFI;
  RuleResult rules = rulesFor(state, press);

  if (rules.holdSound != SOUND_NONE) {
    sound.play(rules.holdSound, now);
  } else if (rules.playChime) {
    debugLine(F("CHIME"));
    sound.play(SOUND_CHIME, now);
  }

  runPressAction(rules.action, now);
  updateSound(now);
}

// ============================================================================
// 12 / 24 HOUR SWITCH (Nano; the Wi-Fi boards use the setup page)
// ============================================================================

#if !HAS_WIFI
/** Switches between 12 and 24 hour format, saves it in EEPROM and scrolls the new format. */
static void toggleTimeFormat() {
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
static void checkPowerCycles() {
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
static bool scrollWifiTexts(PressAction action) {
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

#if HAS_WIFI
// ============================================================================
// WEB UI (Wi-Fi boards; the routes are in WebUi.cpp)
// ============================================================================

/**
 * Applies what the setup page or the web UI changed, and saves it a few seconds later.
 * @param changed CHANGED_ bits from WebForm.h, 0 when only the network or the PIN changed
 */
void clockSettingsChanged(uint16_t changed, bool format24) {
  if (format24 != is24Hour) {
    is24Hour = format24;
    EEPROM.write(EEPROM_TIME_FORMAT_ADDR, is24Hour ? 1 : 0);
    formatScrollDue = true;
    shownDigits = TimeDigits();  // all digits are drawn again
  }
  if (changed & CHANGED_ZONE) {
    netZoneChanged();
    sunDay = NO_DAY;
    shownDigits = TimeDigits();
    events.timeJumped();  // alarms the new local time jumped over do not ring
    reminders.timeJumped();
  }
  if (changed & CHANGED_POSITION) {
    savedPosition = { settings.latitude, settings.longitude };
    sunDay = NO_DAY;
  }
  if (changed & CHANGED_BRIGHTNESS) {
    lightSensor.setRange(nightBrightness(), dayBrightness());
    updateBrightness();
  }
  if (changed & CHANGED_CHIME) events.setChime(settings.hourlyChime, nightStartHour(), nightEndHour());
  if (changed & CHANGED_POWER) {
    netPowerSaving(settings.powerSaving, millis());
    cpuSpeed(settings.powerSaving);
  }
  settingsChanged();
}

/** A new alarm list from the web UI. ALARM_OFF in days switches an alarm off. */
void clockSetAlarms(const AlarmSetting* list, uint8_t count) {
  // The live states and the saved days are carried apart: a stop under a test time is not saved
  AlarmState live[MAX_ALARMS], saved[MAX_ALARMS], savedNew[MAX_ALARMS];
  for (uint8_t i = 0; i < MAX_ALARMS; i++) saved[i].doneDay = settings.alarmDoneDays[i];
  carryAlarmStates(settings.alarms, alarmStates, settings.alarmCount, list, live, count);
  carryAlarmStates(settings.alarms, saved, settings.alarmCount, list, savedNew, count);
  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    alarmStates[i] = i < count ? live[i] : AlarmState();
    settings.alarmDoneDays[i] = i < count ? savedNew[i].doneDay : NO_DAY;
    settings.alarms[i] = i < count ? list[i] : AlarmSetting();
  }
  settings.alarmCount = count;
  useEventLists();
  settingsChanged();
}

/** A new reminder list from the web UI */
void clockSetReminders(const Reminder* list, uint8_t count) {
  // As clockSetAlarms(): a clear under a test time is not saved
  uint16_t live[MAX_REMINDERS], saved[MAX_REMINDERS];
  carryClearedDays(settings.reminders, reminderClearedDays, settings.reminderCount, list, live, count);
  carryClearedDays(settings.reminders, settings.reminderClearedDays, settings.reminderCount, list, saved, count);
  for (uint8_t i = 0; i < MAX_REMINDERS; i++) {
    reminderClearedDays[i] = i < count ? live[i] : NO_DAY;
    settings.reminderClearedDays[i] = i < count ? saved[i] : NO_DAY;
    settings.reminders[i] = i < count ? list[i] : Reminder();
  }
  settings.reminderCount = count;
  useEventLists();
  settingsChanged();
}

/** A message from the web UI. It takes the place of the one before. */
void clockShowMessage(const char* text, uint8_t minutes) {
  message.show(text, minutes, millis());
  if (messageScrolling) scrollBreaks++;  // the old one stops, the new one starts
  debugLine(F("MESSAGE"));
}

/** Stops the message, from the web UI or a short press */
void clockStopMessage() {
  message.stop();
  if (messageScrolling) scrollBreaks++;
}

/** What Home Assistant shows */
void clockHaStates(HaStates* states) {
  states->day = settings.dayBrightness;
  states->night = settings.nightBrightness;
  states->mode = settings.brightnessMode;
  states->chime = settings.hourlyChime != 0;
  states->ringing = events.ringing();
  states->source = timeValid ? timeSource : (uint8_t)TIME_FROM_NONE;
  states->sats = (uint8_t)countSatsInView();
  memcpy(states->text, message.text(), sizeof(states->text));  // "" when none shows
}

/** A command from Home Assistant, as the web UI would do it */
void clockHaCommand(const HaCommand& command) {
  uint16_t changed = 0;
  switch (command.kind) {
    case HA_COMMAND_TEXT:
      clockShowMessage(command.text, 0);
      return;
    case HA_COMMAND_STOP:
      if (events.ringing() || events.snoozed()) {
        if (events.stop()) saveEventDays();
        debugLine(F("ALARM STOPPED BY HOME ASSISTANT"));
      }
      return;
    case HA_COMMAND_DAY:
      settings.dayBrightness = command.value;
      changed = CHANGED_BRIGHTNESS;
      break;
    case HA_COMMAND_NIGHT:
      settings.nightBrightness = command.value;
      changed = CHANGED_BRIGHTNESS;
      break;
    case HA_COMMAND_MODE:
      settings.brightnessMode = command.value;
      changed = CHANGED_BRIGHTNESS;
      break;
    case HA_COMMAND_CHIME:
      settings.hourlyChime = command.value;
      changed = CHANGED_CHIME;
      break;
    default:
      return;
  }
  clockSettingsChanged(changed, is24Hour);
}

/** Beeps and scrolls the message when it is due. Called from loop() when no alarm rings and no reminder waits. */
static void showMessage() {
  if (!message.due(millis())) return;
  char text[REMINDER_TEXT_SIZE];
  memcpy(text, message.text(), sizeof(text));  // the web UI may change the message during the scroll
  bool beep;
  uint8_t id = message.started(&beep);
  if (beep) sound.play(SOUND_MESSAGE, millis());
  uint8_t breaks = scrollBreaks;
  messageScrolling = true;
  scrollText(text);
  messageScrolling = false;
  message.ended(id, scrollBreaks != breaks, millis());
}

/** The time from the phone. GPS and NTP take over when they give the time. */
void clockSetPhoneTime(uint32_t utc2000, uint32_t secondStartMs) {
  testTime = false;
  ownClock.set(utc2000, secondStartMs, 0);  // no time limit
  timeSource = TIME_FROM_PHONE;
  timeSetMs = millis();
  events.timeJumped();  // as after a start: alarms passed by the jump do not ring
  reminders.timeJumped();
  debugLine(F("TIME FROM THE PHONE"));
}

/** The clock part of the web UI state. */
void clockStateView(StateView* view) {
  uint32_t now = millis();
  if (timeValid) {
    uint32_t utc = ownClock.seconds();
    view->utc1970 = utc + 946684800UL;
    view->offsetSeconds = utcOffsetSeconds(utc);
    view->source = timeSource;
    view->agoSeconds = (now - timeSetMs) / 1000;
  } else {
    view->source = TIME_FROM_NONE;
    view->agoSeconds = -1;
  }
  view->is24Hour = is24Hour;
  view->gpsData = gpsSendingData();
  view->satsSeen = countSatsInView();
  view->satsUsed = gps.satellites.isValid() ? gps.satellites.value() : 0;
  view->gpsFix = gps.location.isValid() && gps.location.age() < GPS_NO_DATA_TIMEOUT_MS;

  NextAlarm next;
  view->hasAlarm = timeValid && nextAlarm(activeAlarms, alarmStates, alarmCount(), localSecondsNow(), &next);
  if (view->hasAlarm) {
    view->alarmHour = next.hour;
    view->alarmMinute = next.minute;
    view->alarmDays = next.daysAhead;
  }
  view->ring = events.ringing() ? RING_RINGING : events.snoozed() ? RING_SNOOZED : RING_IDLE;
  view->message = message.showing() ? message.text() : nullptr;
  view->messageLeft = message.secondsLeft(now);
  view->brightness = matrixBrightness;

  // 8 rows of 32 pixels, 4 bytes a row, the left pixel in the top bit
  for (uint8_t y = 0; y < 8; y++) {
    for (uint8_t x = 0; x < 32; x++) {
      if (ledMatrix.getPixel(x, y)) view->frame[y * 4 + x / 8] |= 0x80 >> (x % 8);
    }
  }
}

/** The clock part of GET /api/system. */
void clockSystemView(SystemView* view) {
  view->gpsChars = gps.charsProcessed();
  view->gpsGood = gps.passedChecksum();
  view->gpsBad = gps.failedChecksum();
  view->light = ldrRead();  // read now, in any brightness mode: one read per request
  view->lightMax = 1023;  // ldrRead() reads 10 bits on every board (board.h)
}

/** The clock part of GET /api/pins. */
void clockPinsView(PinsView* view) {
  view->modules = MATRIX_MODULES;
}

static bool firmwareBar = false;  // the matrix shows the firmware upload

/**
 * The firmware upload runs inside the web server, so the loop and any scroll wait for it.
 * A frame across the matrix fills from the left. The bar stays until the restart.
 */
void clockFirmwareProgress(int8_t percent) {
  if (percent < 0) {
    if (!firmwareBar) return;
    firmwareBar = false;
    ledMatrix.fillScreen(LOW);
    ledMatrix.write();
    shownDigits = TimeDigits();  // all digits are drawn again
    return;
  }
  if (!firmwareBar) {
    firmwareBar = true;
    scrollBreaks++;  // a scroll that was running stops after the upload
  }
  int width = ledMatrix.width();
  ledMatrix.fillScreen(LOW);
  ledMatrix.drawRect(0, 1, width, 6, HIGH);
  ledMatrix.fillRect(1, 2, (width - 2) * percent / 100, 4, HIGH);
  ledMatrix.write();
}
#endif

// ============================================================================
// SETUP AND LOOP
// ============================================================================

void setup() {
  #if HAS_WIFI
  fwBegin();  // first: a new firmware that hangs in setup() still goes back to the old one
  #endif
  #if ENABLE_SERIAL_DEBUG || HAS_WIFI
  #if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  // Serial on the chip's own USB port (S3 super mini, C3). Plugged into a computer with no
  // program reading the port, each print waited up to 2 s and the web page stopped
  // answering. Now a print never waits and is dropped when nobody reads. 2 KB holds the
  // longest Improv reply, the network list.
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
  #endif
  Serial.begin(115200);  // the Wi-Fi boards also take the install page's Wi-Fi setup here
  #endif
  storageBegin();
  #if HAS_WIFI
  loadSettings();
  pinsStart(settings.pins);  // the pins from the Hardware screen, before any pin starts
  #endif
  gpsBegin();
  pinMode(buttonPin(), INPUT_PULLUP);
  buzzerBegin();
  ldrBegin();
  #if HAS_WIFI
  if (settings.powerSaving) cpuSpeed(true);
  events.setChime(settings.hourlyChime, nightStartHour(), nightEndHour());
  lightSensor.setRange(nightBrightness(), dayBrightness());
  #endif
  loadEventDays();
  #if HAS_WIFI
  useEventLists();
  #endif
  #if USE_SUN
  loadPosition();
  #endif

  spiBegin();
  ledMatrix.setCsPin(matrixCsPin());
  ledMatrix.begin();
  ledMatrix.setIntensity(LED_BRIGHTNESS_LOW);
  ledMatrix.setTextWrap(false);  // letters slide in at the right edge instead of jumping to a new line
  for (int module = 0; module < MATRIX_MODULES; module++) {
    ledMatrix.setRotation(module, 1);  // each 8x8 module is turned 90 degrees clockwise
  }

  is24Hour = EEPROM.read(EEPROM_TIME_FORMAT_ADDR) == 1;
  wifiBegin();
  #if !HAS_WIFI
  checkPowerCycles();
  #endif

  // Start up animation: random pixels light up. It also gives time to cut the power
  // again for the 12/24 hour switch.
  seedRandom();
  for (int i = 0; i < ledMatrix.width() * ledMatrix.height(); i++) {
    ledMatrix.drawPixel(randomBelow(ledMatrix.width()), randomBelow(ledMatrix.height()), HIGH);
    ledMatrix.write();
    waitMs(5);
  }

  #if HAS_WIFI
  if (settings.welcomeText[0] != '\0') scrollText(settings.welcomeText);
  #else
  scrollText(F(WELCOME_MESSAGE));
  #endif
  #if !HAS_WIFI
  EEPROM.put(EEPROM_POWER_CYCLE_ADDR, (uint32_t)0);  // this start was not cut short
  storageCommit();
  #endif
}

void loop() {
  readGps();
  serviceEvents();
  #if HAS_WIFI
  if (firmwareBar) return;  // a new firmware is written: the bar stays until the restart
  #endif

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
  // A message from the web UI waits while an alarm rings or a reminder waits to scroll
  if (messageShowing() && !events.ringing() && !reminderScrollDue) showMessage();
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

    // The info scroll waits while an alarm rings or a message shows
    static unsigned long lastDateMs = 0;
    if (millis() - lastDateMs >= infoEveryMs() && !events.ringing() && !messageShowing()) {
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
