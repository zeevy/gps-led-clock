/**
 * @file Frame.cpp
 * @brief The picture on the 32x8 matrix, and the drawing the clock uses
 * @license MIT
 */

#include "Frame.h"

#include <string.h>

#include "Font.h"

void Frame::clear() {
  for (int y = 0; y < FRAME_HEIGHT; y++) {
    for (int i = 0; i < FRAME_ROW_BYTES; i++) {
      if (data_[y * FRAME_ROW_BYTES + i]) changed_ |= 1 << y;
    }
  }
  memset(data_, 0, sizeof(data_));
}

void Frame::setPixel(int x, int y, bool on) {
  if (x < 0 || x >= FRAME_WIDTH || y < 0 || y >= FRAME_HEIGHT) return;
  uint8_t& cell = data_[y * FRAME_ROW_BYTES + x / 8];
  uint8_t bit = 0x80 >> (x % 8);
  uint8_t was = cell;
  cell = on ? cell | bit : cell & (uint8_t)~bit;
  if (cell != was) changed_ |= 1 << y;
}

bool Frame::pixel(int x, int y) const {
  if (x < 0 || x >= FRAME_WIDTH || y < 0 || y >= FRAME_HEIGHT) return false;
  return data_[y * FRAME_ROW_BYTES + x / 8] & (0x80 >> (x % 8));
}

void Frame::fillRect(int x, int y, int width, int height, bool on) {
  for (int column = x; column < x + width; column++) {
    for (int row = y; row < y + height; row++) setPixel(column, row, on);
  }
}

void Frame::drawRect(int x, int y, int width, int height, bool on) {
  if (width <= 0 || height <= 0) return;
  fillRect(x, y, width, 1, on);
  fillRect(x, y + height - 1, width, 1, on);
  fillRect(x, y, 1, height, on);
  fillRect(x + width - 1, y, 1, height, on);
}

void Frame::letter(int x, int y, char c, bool clearBehind) {
  if (x >= FRAME_WIDTH || y >= FRAME_HEIGHT || x + LETTER_WIDTH <= 0 || y + FONT_ROWS <= 0) return;
  const uint8_t* columns = fontLetter(c);
  for (int i = 0; i < FONT_COLUMNS; i++) {
    uint8_t line = readFlashByte(columns + i);
    for (int j = 0; j < FONT_ROWS; j++, line >>= 1) {
      if (line & 1) setPixel(x + i, y + j, true);
      else if (clearBehind) setPixel(x + i, y + j, false);
    }
  }
  if (clearBehind) fillRect(x + FONT_COLUMNS, y, LETTER_WIDTH - FONT_COLUMNS, FONT_ROWS, false);
}

void Frame::text(int x, int y, const char* text, bool inFlash) {
  for (; x < FRAME_WIDTH; text++, x += LETTER_WIDTH) {
    char c = inFlash ? (char)readFlashByte(text) : *text;
    if (c == '\0') return;
    letter(x, y, c, false);
  }
}

void Frame::picture(int x, int y, const uint8_t rows[PICTURE_SIZE]) {
  for (int row = 0; row < PICTURE_SIZE; row++) {
    for (int column = 0; column < PICTURE_SIZE; column++) {
      if (rows[row] & (0x80 >> column)) setPixel(x + column, y + row, true);
    }
  }
}
