/**
 * @file Max7219.h
 * @brief Sends the frame to the MAX7219 modules of the matrix
 *
 * The modules sit in one row, each turned 90 degrees. The left module, the first 8
 * columns, is the one wired to the board. Only the rows of the frame that changed are sent.
 *
 * @license MIT
 */

#ifndef MAX7219_H
#define MAX7219_H

#include <Arduino.h>
#include <Frame.h>

/**
 * @brief Clears the modules and switches them on. Call it once, after spiBegin().
 * @param brightness 0 to 15
 */
void max7219Begin(uint8_t csPin, uint8_t brightness, Frame& frame);

/** @brief Sets the brightness, 0 to 15 */
void max7219Brightness(uint8_t brightness);

/**
 * @brief Sends the settings again, and the whole frame at the next max7219Send(). This
 * wakes up a module that reset and went blank.
 */
void max7219Wake(Frame& frame);

/** @brief Sends the rows of the frame that changed since the last send */
void max7219Send(Frame& frame);

#endif // MAX7219_H
