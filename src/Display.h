/**
 * @file Display.h
 * @brief The LED matrix: the time, the brightness, the light sensor and the scroll
 *
 * @license MIT
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>

#include "ClockSetup.h"

#if HAS_WIFI
#include <WebJson.h>
#endif

const int MATRIX_MODULES = 4;  // 8x8 modules in one row: 32x8 pixels

/** @brief Starts the matrix. Call it once in setup(). */
void displayBegin();

/** @brief The start up animation: random pixels light up */
void showSparkle();

/** @brief Draws the time. Digits that changed slide in, and the colon toggles. */
void drawClock();

/** @brief While an alarm rings: the whole time blinks, at day brightness */
void drawRingingClock();

/** @brief The next drawClock() draws all digits again */
void redrawClock();

/** @brief Low brightness at night and high in the day, or the light sensor's brightness */
void updateBrightness();

#if USE_LDR
/** @brief Reads the light sensor every LDR_READ_MS and sets the brightness */
void readLightSensor(unsigned long now);
#endif

#if HAS_WIFI
/** @brief The light sensor maps to the day and night brightness of the settings */
void lightRangeFromSettings();
#endif

/**
 * @brief Scrolls a text from the right edge until it has left the screen on the left.
 * The GPS is read during the whole scroll. The scroll stops when stopScroll() is called.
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
void scrollTextAndIcon(const char* text, bool textInFlash, uint8_t* icon);

/** @brief Scrolls a text that is in RAM, for example one made with formatDate() */
void scrollText(const char* text);

/** @brief Scrolls a text that is in flash, for example scrollText(F("HELLO")) */
void scrollText(const __FlashStringHelper* text);

/** @brief Goes up when an alarm or a reminder starts, or the reminders are cleared. A scroll stops when it changes. */
uint8_t scrollBreakCount();

/** @brief Stops the scroll that runs now */
void stopScroll();

#if HAS_WIFI

/** @brief The matrix shows the firmware upload */
bool firmwareBarShown();

/** @brief The brightness and the picture on the matrix, for the web UI */
void displayFillView(StateView* view);

#if ENABLE_SERIAL_DEBUG
/** @brief Prints the picture on the matrix to the serial log: 8 rows of 32, '#' on and '.' off */
void printFrame();
#endif
#endif

#endif // DISPLAY_H
