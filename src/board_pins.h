/**
 * @file board_pins.h
 * @brief The pins of the Wi-Fi boards: the board's own, or the ones set on the Hardware
 * screen of the web page
 *
 * board.h includes this in the ESP8266 and ESP32 blocks, after it sets PIN_CHIP and the
 * pin macros. The Nano has no web page, so its pins stay the build's.
 *
 * @license MIT
 */

#ifndef BOARD_PINS_H
#define BOARD_PINS_H

#include <PinRules.h>

#define BOARD_PIN_LIST { (int8_t)MOSI, (int8_t)SCK, (int8_t)PIN_MATRIX_CS, (int8_t)PIN_GPS_RX, \
                         (int8_t)PIN_BUTTON, (int8_t)PIN_BUZZER, (int8_t)PIN_LDR }

/** The board's own pins, in PinRole order */
static const int8_t BOARD_PINS[PIN_ROLES] = BOARD_PIN_LIST;

/** The pins the clock runs with: the board's own until pinsStart() */
inline int8_t* pinsNow() {
  static int8_t pins[PIN_ROLES] = BOARD_PIN_LIST;
  return pins;
}

/**
 * Takes the pins saved from the Hardware screen (Settings::pins). A saved pin that this
 * board does not allow for its job gives the board's own pin for that job. Two jobs on
 * one pin, for example after a new release moved a board pin onto a saved one, give
 * the board's own pins for all jobs.
 */
inline void pinsStart(const int8_t* saved) {
  pinsInUse(PIN_CHIP, saved, BOARD_PINS, pinsNow());
}

inline uint8_t buttonPin() {
  return (uint8_t)pinsNow()[ROLE_BUTTON];
}

inline uint8_t matrixCsPin() {
  return (uint8_t)pinsNow()[ROLE_CS];
}

#endif // BOARD_PINS_H
