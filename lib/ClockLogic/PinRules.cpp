/**
 * @file PinRules.cpp
 * @brief Which pins the Hardware screen offers (see PinRules.h)
 *
 * Checked against the strapping, flash, USB and serial pin tables of each chip's data
 * sheet, and the variant files of arduino-esp32 3.3.12 and the ESP8266 core 3.1.2.
 *
 * @license MIT
 */

#include "PinRules.h"

#define P(n) (1ULL << (n))

/** The pins of one chip: for an output, for an input with a pull-up, on ADC1, and for the button only */
struct ChipPins {
  uint64_t output;
  uint64_t input;
  uint64_t adc;
  uint64_t button;
};

// Classic ESP32: 0, 2, 5, 12 and 15 are strap pins, 1 and 3 the serial monitor, 6 to 11
// the flash, 2 the DevKit LED. 34 to 39 are input only with no pull-up.
static const uint64_t ESP32_PINS = P(4) | P(13) | P(14) | P(16) | P(17) | P(18) | P(19) | P(21) | P(22) | P(23) |
                                   P(25) | P(26) | P(27) | P(32) | P(33);
// S2: 0, 45 and 46 are strap pins, 19 and 20 USB, 26 to 32 flash and PSRAM, 43 and 44
// the serial monitor, 15 the S2 mini LED.
static const uint64_t S2_PINS = P(1) | P(2) | P(3) | P(4) | P(5) | P(6) | P(7) | P(8) | P(9) | P(10) | P(11) |
                                P(12) | P(13) | P(14) | P(16) | P(17) | P(18) | P(21) | P(33) | P(34) | P(35) |
                                P(36) | P(37) | P(38) | P(39) | P(40);
// S3: 0, 3, 45 and 46 are strap pins, 19 and 20 USB, 26 to 32 flash and PSRAM, 33 to 37
// octal PSRAM on some modules, 43 and 44 the serial monitor, 38 or 48 the DevKit LED.
static const uint64_t S3_PINS = P(1) | P(2) | P(4) | P(5) | P(6) | P(7) | P(8) | P(9) | P(10) | P(11) | P(12) |
                                P(13) | P(14) | P(15) | P(16) | P(17) | P(18) | P(21) | P(39) | P(40) | P(41) |
                                P(42) | P(47);
// C3: 2, 8 and 9 are strap pins, 8 the super mini LED, 12 to 17 flash, 18 and 19 USB,
// 20 and 21 the serial monitor.
static const uint64_t C3_PINS = P(0) | P(1) | P(3) | P(4) | P(5) | P(6) | P(7) | P(10);
// C6: 4, 5, 8, 9 and 15 are strap pins, 8 the DevKit LED, 12 and 13 USB, 16 and 17 the
// serial monitor, 24 to 30 flash. 10, 11 and 14 are not on the module.
static const uint64_t C6_PINS = P(0) | P(1) | P(2) | P(3) | P(6) | P(7) | P(18) | P(19) | P(20) | P(21) | P(22) |
                                P(23);

static const ChipPins CHIPS[] = {
  // CHIP_ESP32
  { ESP32_PINS, ESP32_PINS, P(32) | P(33) | P(34) | P(35) | P(36) | P(39), P(0) },
  // CHIP_ESP32S2
  { S2_PINS, S2_PINS, P(1) | P(2) | P(3) | P(4) | P(5) | P(6) | P(7) | P(8) | P(9) | P(10), P(0) },
  // CHIP_ESP32S3
  { S3_PINS, S3_PINS, P(1) | P(2) | P(4) | P(5) | P(6) | P(7) | P(8) | P(9) | P(10), P(0) },
  // CHIP_ESP32C3
  { C3_PINS, C3_PINS, P(0) | P(1) | P(3) | P(4), P(9) },
  // CHIP_ESP32C6
  { C6_PINS, C6_PINS, P(0) | P(1) | P(2) | P(3) | P(6), P(9) },
  // CHIP_ESP8266 (D1 mini): 1 and 3 are the serial monitor, 6 to 11 the flash, 12 the
  // SPI MISO pin, 13 and 14 the matrix. 0, 2 and 15 are strap pins: 0 and 2 must be high
  // at start, which the button's pull-up keeps, and 15 must be low, which a CS or the
  // buzzer's transistor keeps. 16 has no pull-up and no interrupt, so it is an output only.
  { P(4) | P(5) | P(15) | P(16), P(4) | P(5), 0, P(0) | P(2) },
};

static const char* const KEYS[PIN_ROLES] = { "din", "clk", "cs", "gps", "button", "buzzer", "ldr" };
static const char* const NAMES[PIN_ROLES] = { "Matrix DIN", "Matrix CLK", "Matrix CS", "GPS", "Button", "Buzzer",
                                              "Light sensor" };

const char* pinRoleKey(PinRole role) {
  return role < PIN_ROLES ? KEYS[role] : "";
}

const char* pinRoleName(PinRole role) {
  return role < PIN_ROLES ? NAMES[role] : "";
}

static uint64_t roleMask(PinChip chip, PinRole role) {
  if (chip > CHIP_ESP8266) return 0;
  const ChipPins& pins = CHIPS[chip];
  switch (role) {
    case ROLE_DIN:
    case ROLE_CLK:
      return chip == CHIP_ESP8266 ? 0 : pins.output;  // the D1 mini's hardware SPI pins only
    case ROLE_CS:
    case ROLE_BUZZER:
      return pins.output;
    case ROLE_GPS:
      return pins.input;
    case ROLE_BUTTON:
      return pins.input | pins.button;
    case ROLE_LDR:
      return pins.adc;
    default:
      return 0;
  }
}

bool pinAllowed(PinChip chip, PinRole role, int8_t pin, const int8_t* defaults) {
  if (role >= PIN_ROLES) return false;
  if (pin == defaults[role]) return true;
  if (pin < 0 || pin > 63) return false;
  return (roleMask(chip, role) & P(pin)) != 0;
}

size_t pinOptions(PinChip chip, PinRole role, const int8_t* defaults, int8_t* out, size_t max) {
  size_t count = 0;
  for (int8_t pin = 0; pin < 64 && count < max; pin++) {
    if (pinAllowed(chip, role, pin, defaults)) out[count++] = pin;
  }
  return count;
}

PinProblem pinsCheck(PinChip chip, const int8_t* pins, const int8_t* defaults, PinRole* role, PinRole* other) {
  for (uint8_t i = 0; i < PIN_ROLES; i++) {
    if (!pinAllowed(chip, (PinRole)i, pins[i], defaults)) {
      *role = (PinRole)i;
      return PINS_NOT_ALLOWED;
    }
  }
  for (uint8_t i = 0; i < PIN_ROLES; i++) {
    for (uint8_t j = i + 1; j < PIN_ROLES; j++) {
      if (pins[i] == pins[j]) {
        *role = (PinRole)i;
        *other = (PinRole)j;
        return PINS_TWICE;
      }
    }
  }
  return PINS_OK;
}

void pinsInUse(PinChip chip, const int8_t* saved, const int8_t* defaults, int8_t* out) {
  for (uint8_t i = 0; i < PIN_ROLES; i++) {
    bool own = saved[i] != PIN_DEFAULT && pinAllowed(chip, (PinRole)i, saved[i], defaults);
    out[i] = own ? saved[i] : defaults[i];
  }
  PinRole role, other;
  if (pinsCheck(chip, out, defaults, &role, &other) != PINS_OK) {
    for (uint8_t i = 0; i < PIN_ROLES; i++) out[i] = defaults[i];
  }
}

void pinsToSave(const int8_t* chosen, const int8_t* defaults, int8_t* saved) {
  for (uint8_t i = 0; i < PIN_ROLES; i++) saved[i] = chosen[i] == defaults[i] ? PIN_DEFAULT : chosen[i];
}
