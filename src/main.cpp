/**
 * @file main.cpp
 * @brief GPS clock with a 32x8 LED matrix (4 MAX7219 modules).
 *
 * What it does:
 * - Takes the time from the GPS and adds the time zone offset. It needs only the GPS
 *   time, not a position fix, so it works indoors.
 * - Shows hours and minutes. A digit slides in when it changes and the colon blinks.
 *   In 12 hour mode the bottom right pixel is on after noon (PM).
 * - Every DATE_DISPLAY_INTERVAL_MS it scrolls the date, the moon phase with a picture
 *   of the moon and the satellites in view.
 * - Without GPS time it scrolls "WAITING FOR GPS TIME" and the satellites in view.
 *   Without any GPS data it scrolls NO_GPS_DATA_MESSAGE.
 * - Lower brightness at night.
 * - 12 or 24 hour format: cut the power during the start up animation 5 times in a
 *   row, and the next start switches the format.
 *
 * Settings are in config.h, pins in board.h, and the logic that needs no hardware
 * (date maths, moon, text) in lib/ClockLogic. setup() and loop() are at the end of
 * this file.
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

#include "config.h"
#include "board.h"

// ============================================================================
// FIXED VALUES (the settings are in config.h)
// ============================================================================

const int MATRIX_MODULES = 4;                   // 8x8 modules in one row: 32x8 pixels
const int CHAR_WIDTH = 6;                       // 5x7 font: 5 columns per letter plus 1 blank column
const unsigned long CLOCK_REFRESH_MS = 500;     // The clock is redrawn and the colon toggles this often
const unsigned long SCROLL_FRAME_MS = 35;       // Scrolling text moves 1 pixel this often
const unsigned long DIGIT_SLIDE_FRAME_MS = 25;  // A changing digit moves 1 pixel this often
const unsigned long ICON_HOLD_MS = 2000;        // The moon scroll pauses this long with the moon on screen

// Left edge of each digit of the time. The colon is a 2x2 block at x 14-15, y 3-4.
const int HOUR_TENS_X = 1;
const int HOUR_ONES_X = 7;
const int MINUTE_TENS_X = 18;
const int MINUTE_ONES_X = 25;

// Time zone offset in seconds
const long UTC_OFFSET_SECONDS = (TIMEZONE_OFFSET_HOURS * 60L + TIMEZONE_OFFSET_MINUTES) * 60L;

// EEPROM layout (board.h STORAGE_SIZE must cover it)
const int EEPROM_TIME_FORMAT_ADDR = 0;    // 1 byte: 1 = 24 hour, anything else = 12 hour
const int EEPROM_POWER_CYCLE_ADDR = 1;    // 4 bytes: starts in a row that were cut short
const uint32_t POWER_CYCLE_THRESHOLD = 5; // After this many cut short starts, the next start switches 12/24 hour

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

uint32_t utcSeconds;       // Current UTC time, in seconds from 2000-01-01
DateTimeParts localTime;   // Current local time, split into year, month, day, hour and so on
bool is24Hour = false;
bool colonOn = false;
unsigned long lastGoodSentenceMs = 0;  // When the last GPS sentence with a good checksum arrived
TimeDigits shownDigits;                // The digits on the screen now. A space means "draw it again".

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

/**
 * Waits like delay(), but keeps reading the GPS, so no characters are lost.
 * delay(1), not yield(), so lower priority tasks (the ESP32 idle task) also run
 * during a long scroll.
 */
void waitMs(unsigned long ms) {
  unsigned long start = millis();
  do {
    readGps();
    delay(1);
  } while (millis() - start < ms);
}

/**
 * True if the GPS gives a real date and time, updated in the last GPS_TIME_MAX_AGE_MS.
 *
 * Indoors the GPS often sees satellites but has no position fix. It still sends the
 * time, from a satellite it can decode or from its backup clock. So no fix is needed.
 * Without any time the GPS sends empty fields, which read as the year 2000, so the
 * year check filters that out.
 */
bool hasGpsTime() {
  return gps.date.isValid() && gps.time.isValid() &&
         gps.date.year() >= MIN_VALID_GPS_YEAR &&
         gps.time.age() < GPS_TIME_MAX_AGE_MS;
}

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
 */
void printGpsStatus() {
  Serial.print(F("GPS chars="));
  Serial.print(gps.charsProcessed());
  Serial.print(F(" ok="));
  Serial.print(gps.passedChecksum());
  Serial.print(F(" bad="));
  Serial.print(gps.failedChecksum());
  Serial.print(F(" sats="));
  Serial.println(gps.satellites.isValid() ? gps.satellites.value() : 0);
}
#endif

// ============================================================================
// SCROLLING TEXT
// ============================================================================

/**
 * Scrolls a text from the right edge until it has left the screen on the left.
 * The GPS is read during the whole scroll.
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
// TIME AND BRIGHTNESS
// ============================================================================

/** Turns the GPS date and time (UTC) into utcSeconds and localTime. */
void updateLocalTime() {
  utcSeconds = secondsSince2000(gps.date.year(), gps.date.month(), gps.date.day(),
                                gps.time.hour(), gps.time.minute(), gps.time.second());
  localTime = dateTimeFromSeconds(utcSeconds + UTC_OFFSET_SECONDS);
}

/** Low brightness from NIGHT_START_HOUR until NIGHT_END_HOUR, high brightness in the day. */
void updateBrightness() {
  static int shownBrightness = -1;
  int brightness = isNightHour(localTime.hour, NIGHT_START_HOUR, NIGHT_END_HOUR)
                     ? LED_BRIGHTNESS_LOW : LED_BRIGHTNESS_HIGH;
  if (brightness != shownBrightness) {
    ledMatrix.setIntensity(brightness);
    shownBrightness = brightness;
  }
}

// ============================================================================
// CLOCK
// ============================================================================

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

  if (!is24Hour) {
    ledMatrix.drawPixel(ledMatrix.width() - 1, ledMatrix.height() - 1, localTime.hour >= 12);
  }
  ledMatrix.fillRect(14, 3, 2, 2, colonOn);
  ledMatrix.write();
  colonOn = !colonOn;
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

/** Called every DATE_DISPLAY_INTERVAL_MS: the date, the moon phase and the satellites in view. */
void scrollDateAndInfo() {
  updateLocalTime();
  scrollDate();
  scrollMoonPhase();
  scrollSatsSeen();
}

// ============================================================================
// 12 / 24 HOUR SWITCH
// ============================================================================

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

// ============================================================================
// SETUP AND LOOP
// ============================================================================

void setup() {
  #if ENABLE_SERIAL_DEBUG
  Serial.begin(115200);
  #endif
  gpsBegin();
  storageBegin();

  spiBegin();
  ledMatrix.begin();
  ledMatrix.setIntensity(LED_BRIGHTNESS_LOW);
  ledMatrix.setTextWrap(false);  // letters slide in at the right edge instead of jumping to a new line
  for (int module = 0; module < MATRIX_MODULES; module++) {
    ledMatrix.setRotation(module, 1);  // each 8x8 module is turned 90 degrees clockwise
  }

  is24Hour = EEPROM.read(EEPROM_TIME_FORMAT_ADDR) == 1;
  checkPowerCycles();

  // Start up animation: random pixels light up. It also gives time to cut the power
  // again for the 12/24 hour switch.
  seedRandom();
  for (int i = 0; i < ledMatrix.width() * ledMatrix.height(); i++) {
    ledMatrix.drawPixel(random(ledMatrix.width()), random(ledMatrix.height()), HIGH);
    ledMatrix.write();
    waitMs(5);
  }

  scrollText(F(WELCOME_MESSAGE));
  EEPROM.put(EEPROM_POWER_CYCLE_ADDR, (uint32_t)0);  // this start was not cut short
  storageCommit();
}

void loop() {
  readGps();

  #if ENABLE_SERIAL_DEBUG
  static unsigned long lastStatusMs = 0;
  if (millis() - lastStatusMs >= GPS_STATUS_INTERVAL_MS) {
    lastStatusMs = millis();
    printGpsStatus();
  }
  #endif

  if (hasGpsTime()) {
    static unsigned long lastClockMs = 0;
    if (millis() - lastClockMs >= CLOCK_REFRESH_MS) {
      lastClockMs = millis();
      drawClock();
    }

    static unsigned long lastDateMs = 0;
    if (millis() - lastDateMs >= DATE_DISPLAY_INTERVAL_MS) {
      lastDateMs = millis();
      scrollDateAndInfo();
    }
  } else if (gpsSendingData()) {
    // The GPS works but has no time yet
    scrollWaitingForTime();
  } else {
    // The GPS sends nothing useful: wiring, power or baud rate problem
    scrollText(F(NO_GPS_DATA_MESSAGE));
  }
}
