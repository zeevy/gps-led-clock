/**
 * @file Display.cpp
 * @brief The LED matrix: the time, the brightness, the light sensor and the scroll
 * @license MIT
 */

#include "Display.h"

#include <limits.h>
#include <Adafruit_GFX.h>  // must come before Max72xxPanel.h, which uses it
#include <Max72xxPanel.h>
#include <ClockLogic.h>
#include <LightSensor.h>

#include "Alerts.h"
#include "ClockApi.h"
#include "ClockTime.h"
#include "Position.h"
#include "Storage.h"

static_assert(MATRIX_MODULES <= MAX72XX_MAX_DISPLAYS, "Max72xxPanel has buffers for MAX72XX_MAX_DISPLAYS");
const int CHAR_WIDTH = 6;                       // 5x7 font: 5 columns per letter plus 1 blank column
const unsigned long SCROLL_FRAME_MS = 35;       // Scrolling text moves 1 pixel this often
const unsigned long DIGIT_SLIDE_FRAME_MS = 25;  // A changing digit moves 1 pixel this often
const unsigned long ICON_HOLD_MS = 2000;        // The moon scroll pauses this long with the moon on screen
const unsigned long LDR_READ_MS = 200;          // The light sensor is read this often

// Left edge of each digit of the time. The colon is a 2x2 block at x 14-15, y 3-4.
const int HOUR_TENS_X = 1;
const int HOUR_ONES_X = 7;
const int MINUTE_TENS_X = 18;
const int MINUTE_ONES_X = 25;

static Max72xxPanel ledMatrix(PIN_MATRIX_CS, MATRIX_MODULES, 1);  // displayBegin() sets the CS pin in use

static bool colonOn = false;
static TimeDigits shownDigits;                // The digits on the screen now. A space means "draw it again".

#if USE_LDR
static LightSensor lightSensor(LDR_DARK, LDR_BRIGHT, LED_BRIGHTNESS_LOW, LED_BRIGHTNESS_HIGH);
static uint8_t lightLevel = LED_BRIGHTNESS_LOW;  // The brightness from the light sensor
#endif
static uint8_t matrixBrightness = LED_BRIGHTNESS_LOW;  // The brightness the matrix shows now

// Goes up when an alarm or a reminder starts, or the reminders are cleared. A scroll
// stops when it changes.
static uint8_t scrollBreaks = 0;

void displayBegin() {
  spiBegin();
  ledMatrix.setCsPin(matrixCsPin());
  ledMatrix.begin();
  ledMatrix.setIntensity(LED_BRIGHTNESS_LOW);
  ledMatrix.setTextWrap(false);  // letters slide in at the right edge instead of jumping to a new line
  for (int module = 0; module < MATRIX_MODULES; module++) {
    ledMatrix.setRotation(module, 1);  // each 8x8 module is turned 90 degrees clockwise
  }
}

/** It also gives time to cut the power again for the 12/24 hour switch. */
void showSparkle() {
  seedRandom();
  for (int i = 0; i < ledMatrix.width() * ledMatrix.height(); i++) {
    ledMatrix.drawPixel(randomBelow(ledMatrix.width()), randomBelow(ledMatrix.height()), HIGH);
    ledMatrix.write();
    waitMs(5);
  }
}

// ============================================================================
// BRIGHTNESS
// ============================================================================

#if HAS_WIFI || BRIGHTNESS_MODE != BRIGHTNESS_LDR
/**
 * Night by BRIGHTNESS_MODE: from sunset to sunrise once there is a position, else
 * from NIGHT_START_HOUR until NIGHT_END_HOUR.
 */
static bool isNight() {
  const DateTimeParts& localTime = localTimeNow();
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
void updateBrightness() {
  static int shownBrightness = -1;
  #if HAS_WIFI
  int brightness = brightnessMode() == BRIGHTNESS_LDR ? lightLevel : isNight() ? nightBrightness() : dayBrightness();
  #elif BRIGHTNESS_MODE == BRIGHTNESS_LDR
  int brightness = lightLevel;
  #else
  int brightness = isNight() ? LED_BRIGHTNESS_LOW : LED_BRIGHTNESS_HIGH;
  #endif
  if (alarmRinging()) brightness = dayBrightness();
  if (brightness != shownBrightness) {
    ledMatrix.setIntensity(brightness);
    shownBrightness = brightness;
    matrixBrightness = brightness;
  }
}

#if USE_LDR
/**
 * Called from serviceEvents(), so the brightness also follows the light during a scroll.
 */
void readLightSensor(unsigned long now) {
  static unsigned long lastReadMs = 0;
  // Read only in the light sensor mode: on the D1 mini, frequent reads disturb the Wi-Fi
  if (brightnessMode() != BRIGHTNESS_LDR || now - lastReadMs < LDR_READ_MS) return;
  lastReadMs = now;
  lightLevel = lightSensor.update(ldrRead());
  updateBrightness();
}
#endif

#if HAS_WIFI
void lightRangeFromSettings() {
  lightSensor.setRange(nightBrightness(), dayBrightness());
}
#endif

// ============================================================================
// CLOCK
// ============================================================================

/** Draws the colon and, in 12 hour mode, the PM pixel in the bottom right corner. */
static void drawColonAndPm(bool colon) {
  if (!clockIs24Hour()) {
    ledMatrix.drawPixel(ledMatrix.width() - 1, ledMatrix.height() - 1, localTimeNow().hour >= 12);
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
 * Called every CLOCK_REFRESH_MS. Digits that changed slide in, the colon toggles, and
 * in 12 hour mode the bottom right pixel shows PM.
 */
void drawClock() {
  updateLocalTime();
  const DateTimeParts& localTime = localTimeNow();
  updateBrightness();
  ledMatrix.resendSettings();  // wakes up a module that reset and went blank

  TimeDigits newDigits = toDigits(localTime.hour, localTime.minute, localTime.second, clockIs24Hour());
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
 * Called every CLOCK_REFRESH_MS while an alarm rings. No slide animation, so each blink
 * is quick.
 */
void drawRingingClock() {
  updateLocalTime();
  const DateTimeParts& localTime = localTimeNow();
  updateBrightness();
  ledMatrix.resendSettings();
  ledMatrix.fillScreen(LOW);
  colonOn = !colonOn;
  if (colonOn) {
    TimeDigits digits = toDigits(localTime.hour, localTime.minute, localTime.second, clockIs24Hour());
    ledMatrix.drawChar(HOUR_TENS_X, 0, digits.hourTens, HIGH, LOW, 1);
    ledMatrix.drawChar(HOUR_ONES_X, 0, digits.hourOnes, HIGH, LOW, 1);
    ledMatrix.drawChar(MINUTE_TENS_X, 0, digits.minTens, HIGH, LOW, 1);
    ledMatrix.drawChar(MINUTE_ONES_X, 0, digits.minOnes, HIGH, LOW, 1);
    drawColonAndPm(true);
  }
  ledMatrix.write();
  shownDigits = TimeDigits();  // after the alarm the clock draws all digits again
}

void redrawClock() {
  shownDigits = TimeDigits();
}

// ============================================================================
// SCROLLING TEXT
// ============================================================================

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

void scrollTextAndIcon(const char* text, bool textInFlash, uint8_t* icon) {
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

void scrollText(const char* text) {
  scrollTextAndIcon(text, false, nullptr);
}

void scrollText(const __FlashStringHelper* text) {
  scrollTextAndIcon(reinterpret_cast<const char*>(text), true, nullptr);
}

uint8_t scrollBreakCount() {
  return scrollBreaks;
}

void stopScroll() {
  scrollBreaks++;
}

// ============================================================================
// WEB UI (Wi-Fi boards)
// ============================================================================

#if HAS_WIFI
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

bool firmwareBarShown() {
  return firmwareBar;
}

void displayFillView(StateView* view) {
  view->brightness = matrixBrightness;

  // 8 rows of 32 pixels, 4 bytes a row, the left pixel in the top bit
  for (uint8_t y = 0; y < 8; y++) {
    for (uint8_t x = 0; x < 32; x++) {
      if (ledMatrix.getPixel(x, y)) view->frame[y * 4 + x / 8] |= 0x80 >> (x % 8);
    }
  }
}
#endif
