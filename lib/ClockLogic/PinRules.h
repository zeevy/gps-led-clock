/**
 * @file PinRules.h
 * @brief Which pins the Hardware screen offers on each chip, and the checks on a new set (tested on the PC)
 *
 * The Wi-Fi boards keep 7 pins in their settings: the matrix DIN, CLK and CS, the GPS,
 * the button, the buzzer and the light sensor. Each one is the board's own pin
 * (PIN_DEFAULT) until the Hardware screen sets another, and the clock reads them only
 * at start. The lists leave out every pin that could stop the board from starting or
 * take away USB and the serial monitor:
 * - the flash and PSRAM pins, the USB pins and the serial monitor pins,
 * - the boot strap pins, and the pins of the board's own LED,
 * - for the light sensor, every pin that is not on ADC1, as ADC2 does not work with
 *   the Wi-Fi on,
 * - on the classic ESP32, pins 34 to 39 for all but the light sensor: they are input
 *   only and have no pull-up.
 * The board's own pin for each job is always offered, and the boot button pin (0 on
 * most chips, 9 on the C3 and C6) can be the button: its pull-up keeps it high at start.
 * On the D1 mini GPIO 2, a strap pin and the LED, can be the button for the same reason,
 * and GPIO 15, a strap pin that must be low at start, can be the CS or the buzzer: the
 * board's pull-down keeps it low.
 * On the D1 mini the matrix DIN and CLK are the hardware SPI pins and A0 is the only
 * analog pin, so those three cannot move.
 *
 * @license MIT
 */

#ifndef PIN_RULES_H
#define PIN_RULES_H

#include <stddef.h>
#include <stdint.h>

/** @brief The jobs of the pins, in the order of Settings::pins */
enum PinRole : uint8_t {
  ROLE_DIN,
  ROLE_CLK,
  ROLE_CS,
  ROLE_GPS,     // the GPS module's TX wire goes here
  ROLE_BUTTON,
  ROLE_BUZZER,
  ROLE_LDR,
  PIN_ROLES
};

enum PinChip : uint8_t { CHIP_ESP32, CHIP_ESP32S2, CHIP_ESP32S3, CHIP_ESP32C3, CHIP_ESP32C6, CHIP_ESP8266 };

const int8_t PIN_DEFAULT = -1;  // a saved pin: the board's own one
const uint8_t PIN_OPTIONS_MAX = 40;

/** @brief The name in the JSON and the form: "din", "clk", "cs", "gps", "button", "buzzer", "ldr" */
const char* pinRoleKey(PinRole role);

/** @brief The name in an error text: "Matrix DIN", "GPS", "Light sensor" */
const char* pinRoleName(PinRole role);

/** @brief True when the pin can do this job on this chip. `defaults` are the board's own pins. */
bool pinAllowed(PinChip chip, PinRole role, int8_t pin, const int8_t* defaults);

/**
 * @brief The pins that can do this job, lowest first
 * @return how many, at most `max`. 1 when the job cannot move.
 */
size_t pinOptions(PinChip chip, PinRole role, const int8_t* defaults, int8_t* out, size_t max);

enum PinProblem : uint8_t { PINS_OK, PINS_NOT_ALLOWED, PINS_TWICE };

/**
 * @brief Checks a full set of 7 pins
 * @param role the first job with a problem
 * @param other for PINS_TWICE, the other job on the same pin
 */
PinProblem pinsCheck(PinChip chip, const int8_t* pins, const int8_t* defaults, PinRole* role, PinRole* other);

/**
 * @brief The pins to use at start: a saved pin when it is allowed, else the board's own.
 * If that gives one pin two jobs, all 7 are the board's own.
 */
void pinsInUse(PinChip chip, const int8_t* saved, const int8_t* defaults, int8_t* out);

/** @brief What to save for a set the page sent: PIN_DEFAULT for each pin that is the board's own */
void pinsToSave(const int8_t* chosen, const int8_t* defaults, int8_t* saved);

#endif /* PIN_RULES_H */
