/**
 * @file Display.cpp
 * @brief The LED matrix: the time, the brightness, the light sensor and the scroll
 * @license MIT
 */

#include "Display.h"

#include <ClockLogic.h>
#include <Frame.h>
#include <LightSensor.h>
#include <ScrollPlan.h>

#include "Alerts.h"
#include "ClockApi.h"
#include "ClockTime.h"
#include "Max7219.h"
#include "Position.h"
#include "Storage.h"

#if ENABLE_SERIAL_DEBUG && HAS_WIFI
#include <LogMask.h>
#endif

static_assert(MATRIX_MODULES * 8 == FRAME_WIDTH, "the frame is as wide as the modules");
const unsigned long SCROLL_FRAME_MS = 35;       // Scrolling text moves 1 pixel this often
const unsigned long DIGIT_SLIDE_FRAME_MS = 25;  // A changing digit moves 1 pixel this often
const unsigned long ICON_HOLD_MS = 2000;        // The moon scroll pauses this long with the moon on screen
const unsigned long LDR_READ_MS = 200;          // The light sensor is read this often

// Left edge of each digit of the time. The colon is a 2x2 block at x 14-15, y 3-4.
const int HOUR_TENS_X = 1;
const int HOUR_ONES_X = 7;
const int MINUTE_TENS_X = 18;
const int MINUTE_ONES_X = 25;

static Frame frame;  // the picture on the matrix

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
  max7219Begin(matrixCsPin(), LED_BRIGHTNESS_LOW, frame);
}

/** It also gives time to cut the power again for the 12/24 hour switch. */
void showSparkle() {
  seedRandom();
  for (int i = 0; i < FRAME_WIDTH * FRAME_HEIGHT; i++) {
    uint8_t x = randomBelow(FRAME_WIDTH);
    uint8_t y = randomBelow(FRAME_HEIGHT);
    frame.setPixel(x, y, true);
    max7219Send(frame);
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
    max7219Brightness(brightness);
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
    frame.setPixel(FRAME_WIDTH - 1, FRAME_HEIGHT - 1, localTimeNow().hour >= 12);
  }
  frame.fillRect(14, 3, 2, 2, colon);
}

/** Slides one digit: the old digit moves down and out while the new one comes in from the top. */
static void slideDigit(char oldDigit, char newDigit, int x) {
  for (int y = 0; y <= FRAME_HEIGHT; y++) {
    frame.letter(x, y - FRAME_HEIGHT, newDigit, true);
    frame.letter(x, y, oldDigit, true);
    max7219Send(frame);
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
  max7219Wake(frame);  // wakes up a module that reset and went blank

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
    logOut().println(timestamp);
  }
  #endif
  shownDigits = newDigits;

  drawColonAndPm(colonOn);
  max7219Send(frame);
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
  max7219Wake(frame);
  frame.clear();
  colonOn = !colonOn;
  if (colonOn) {
    TimeDigits digits = toDigits(localTime.hour, localTime.minute, localTime.second, clockIs24Hour());
    frame.letter(HOUR_TENS_X, 0, digits.hourTens, true);
    frame.letter(HOUR_ONES_X, 0, digits.hourOnes, true);
    frame.letter(MINUTE_TENS_X, 0, digits.minTens, true);
    frame.letter(MINUTE_ONES_X, 0, digits.minOnes, true);
    drawColonAndPm(true);
  }
  max7219Send(frame);
  shownDigits = TimeDigits();  // after the alarm the clock draws all digits again
}

void redrawClock() {
  shownDigits = TimeDigits();
}

// ============================================================================
// SCROLLING TEXT
// ============================================================================

#if ENABLE_SERIAL_DEBUG && HAS_WIFI
static void printPiece(const char* piece, size_t length, bool hide) {
  if (!hide) {
    logOut().write(piece, length);
    return;
  }
  while (length--) logOut().write('*');
}

/** Prints a scroll text to the serial log with the web PIN and the hotspot password as stars */
static void printScrollText(const char* text) {
  maskSecrets(text, printPiece);
  logOut().println();
}
#endif

void scrollTextAndIcon(const char* text, bool textInFlash, const uint8_t* icon) {
  #if ENABLE_SERIAL_DEBUG
  if (textInFlash) logOut().println(reinterpret_cast<const __FlashStringHelper*>(text));
  #if HAS_WIFI
  else printScrollText(text);
  #else
  else logOut().println(text);
  #endif
  #endif

  // An icon comes only with a text in RAM
  ScrollLayout layout = scrollLayout(text, textInFlash ? strlen_P(text) : strlen(text), icon, FRAME_WIDTH, MOON_ICON_SIZE);

  uint8_t breaks = scrollBreaks;
  max7219Wake(frame);  // wakes up a module that reset and went blank
  for (int x = FRAME_WIDTH; x >= -layout.width; x--) {
    frame.clear();
    frame.text(x, 0, text, textInFlash);
    if (icon) frame.picture(x + layout.iconOffset, 0, icon);
    max7219Send(frame);

    if (x == layout.holdX) waitMs(ICON_HOLD_MS);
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
    frame.clear();
    max7219Send(frame);
    shownDigits = TimeDigits();  // all digits are drawn again
    return;
  }
  if (!firmwareBar) {
    firmwareBar = true;
    scrollBreaks++;  // a scroll that was running stops after the upload
  }
  frame.clear();
  frame.drawRect(0, 1, FRAME_WIDTH, 6, true);
  frame.fillRect(1, 2, (FRAME_WIDTH - 2) * percent / 100, 4, true);
  max7219Send(frame);
}

bool firmwareBarShown() {
  return firmwareBar;
}

void displayFillView(StateView* view) {
  view->brightness = matrixBrightness;
  memcpy(view->frame, frame.bytes(), FRAME_BYTES);
}
#endif

#if ENABLE_SERIAL_DEBUG
void printFrame() {
  for (uint8_t y = 0; y < FRAME_HEIGHT; y++) {
    for (uint8_t x = 0; x < FRAME_WIDTH; x++) logOut().write(frame.pixel(x, y) ? '#' : '.');
    logOut().println();  // the log sends each row whole
  }
}
#endif
