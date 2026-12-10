/**
 * @file Max7219.cpp
 * @brief Sends the frame to the MAX7219 modules of the matrix
 * @license MIT
 */

#include "Max7219.h"

#include <SPI.h>

// The MAX7219 takes up to 10 MHz. Lower it with -D MAX7219_SPI_HZ=... for long wires.
#ifndef MAX7219_SPI_HZ
#define MAX7219_SPI_HZ 4000000
#endif

// MAX7219 registers
const uint8_t REG_DIGIT0 = 1;  // then 7 more digit registers, one column of LEDs each
const uint8_t REG_DECODE_MODE = 9;
const uint8_t REG_INTENSITY = 10;
const uint8_t REG_SCAN_LIMIT = 11;
const uint8_t REG_SHUTDOWN = 12;
const uint8_t REG_DISPLAY_TEST = 15;

const uint8_t MODULES = FRAME_ROW_BYTES;  // one module for each byte of a frame row

static uint8_t chipSelect;
static uint8_t intensity;

/**
 * Writes one register in every module. The data for the last module goes out first, so
 * it moves through the others. values: one for each module, or nullptr for `value` in all.
 */
static void writeRegister(uint8_t reg, const uint8_t* values, uint8_t value) {
  SPI.beginTransaction(SPISettings(MAX7219_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(chipSelect, LOW);
  for (int8_t module = MODULES - 1; module >= 0; module--) {
    SPI.transfer(reg);
    SPI.transfer(values ? values[module] : value);
  }
  digitalWrite(chipSelect, HIGH);
  SPI.endTransaction();
}

static void writeSettings() {
  writeRegister(REG_DISPLAY_TEST, nullptr, 0);  // not in test mode
  writeRegister(REG_SCAN_LIMIT, nullptr, 7);    // all 8 digit registers
  writeRegister(REG_DECODE_MODE, nullptr, 0);   // no 7 segment decoding
  writeRegister(REG_INTENSITY, nullptr, intensity);
  writeRegister(REG_SHUTDOWN, nullptr, 1);      // on
}

/** The bits of a byte in the other order */
static uint8_t reversed(uint8_t bits) {
  uint8_t out = 0;
  for (uint8_t i = 0; i < 8; i++, bits >>= 1) out = (uint8_t)(out << 1 | (bits & 1));
  return out;
}

void max7219Begin(uint8_t csPin, uint8_t brightness, Frame& frame) {
  chipSelect = csPin;
  intensity = brightness;
  pinMode(chipSelect, OUTPUT);
  digitalWrite(chipSelect, HIGH);
  // The digit registers hold random data after power on, so the blank frame goes out
  // before the modules are switched on
  frame.markAllRowsChanged();
  max7219Send(frame);
  writeSettings();
}

void max7219Brightness(uint8_t brightness) {
  intensity = brightness;
  writeRegister(REG_INTENSITY, nullptr, intensity);
}

void max7219Wake(Frame& frame) {
  writeSettings();
  frame.markAllRowsChanged();
}

/**
 * Each module is turned 90 degrees: a frame row is one digit register, the top row the
 * last register, and the left pixel goes in the lowest bit.
 */
void max7219Send(Frame& frame) {
  uint8_t rows = frame.changedRows();
  for (uint8_t y = 0; y < FRAME_HEIGHT; y++) {
    if (!(rows & (1 << y))) continue;
    uint8_t values[MODULES];
    for (uint8_t module = 0; module < MODULES; module++) values[module] = reversed(frame.bytes()[y * FRAME_ROW_BYTES + module]);
    writeRegister(REG_DIGIT0 + FRAME_HEIGHT - 1 - y, values, 0);
  }
  frame.rowsSent();
}
