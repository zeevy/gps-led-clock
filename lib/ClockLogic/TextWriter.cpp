/**
 * @file TextWriter.cpp
 * @brief Builds a text in a buffer piece by piece (see TextWriter.h)
 *
 * @license MIT
 */

#include "TextWriter.h"

#include "FlashTables.h"

TextWriter::TextWriter(char* buf, size_t size) : buf_(buf), size_(size) {
  if (size_ > 0) buf_[0] = '\0';
}

void TextWriter::addChar(char c) {
  if (length_ + 1 >= size_) return;  // keep room for the '\0'
  buf_[length_++] = c;
  buf_[length_] = '\0';
}

void TextWriter::addFlash(const char* text) {
  for (char c = readFlashByte(text); c != '\0'; c = readFlashByte(++text)) addChar(c);
}

void TextWriter::addNumber(uint32_t value, uint8_t minDigits) {
  char digits[10];  // 4294967295 has 10
  uint8_t count = 0;
  do {
    digits[count++] = '0' + value % 10;
    value /= 10;
  } while (value > 0 && count < sizeof(digits));
  while (count < minDigits && count < sizeof(digits)) digits[count++] = '0';
  while (count > 0) addChar(digits[--count]);
}
