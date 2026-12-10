/**
 * @file Font.h
 * @brief The 5x7 letters of the matrix, ASCII 32 to 126
 *
 * The clock shows only these letters: keepFontCharacters() and fontSafeText() drop the
 * rest. The letters themselves are in Font.cpp, under the BSD licence of the font they
 * come from.
 *
 * @license MIT
 */

#ifndef FONT_H
#define FONT_H

#include <stdint.h>

#include "FlashTables.h"

const uint8_t FONT_FIRST = 32;  // the space
const uint8_t FONT_LAST = 126;  // the tilde
const uint8_t FONT_LETTERS = FONT_LAST - FONT_FIRST + 1;
const uint8_t FONT_COLUMNS = 5;  // one byte a column, the top pixel in the lowest bit
const uint8_t FONT_ROWS = 8;     // the lowest row is blank in most letters

/** 5x7 font: 5 columns per letter plus 1 blank column */
const int LETTER_WIDTH = 6;

/**
 * @brief The FONT_COLUMNS bytes of a letter, in flash on the Nano and the D1 mini, so
 * read them with readFlashByte(). A letter the font does not have gives the space.
 */
const uint8_t* fontLetter(char c);

#endif // FONT_H
