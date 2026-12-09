/**
 * @file JsonOut.cpp
 * @brief The JSON writer (see JsonOut.h)
 *
 * @license MIT
 */

#include "JsonOut.h"

#include <math.h>
#include <stdio.h>

#include "FlashTables.h"

JsonOut::JsonOut(char* buffer, size_t size) : buffer_(buffer), size_(size) {
  if (size_ > 0) buffer_[0] = '\0';
  else overflow_ = true;
}

void JsonOut::put(char c) {
  if (length_ + 1 >= size_) {
    overflow_ = true;
    return;
  }
  buffer_[length_++] = c;
  buffer_[length_] = '\0';
}

char hexDigit(uint8_t value) {
  static const char HEX_DIGITS[] IN_FLASH = "0123456789abcdef";
  return (char)readFlashByte(&HEX_DIGITS[value & 0x0F]);
}

void JsonOut::put(const char* text) {
  while (*text) put(*text++);
}

void JsonOut::put(FlashText text) {
  const char* at = flashAddress(text);
  for (char c = (char)readFlashByte(at); c != '\0'; c = (char)readFlashByte(++at)) put(c);
}

void JsonOut::putEscaped(const char* text) {
  for (; *text; text++) {
    unsigned char c = (unsigned char)*text;
    if (c == '"' || c == '\\') {
      put('\\');
      put((char)c);
    } else if (c < 0x20) {
      put(F("\\u00"));
      put(hexDigit(c >> 4));
      put(hexDigit(c));
    } else {
      put((char)c);  // UTF-8 bytes as they are
    }
  }
}

void JsonOut::item(FlashText name) {
  uint16_t bit = (uint16_t)(1u << depth_);
  if (!(empty_ & bit)) put(',');
  empty_ &= (uint16_t)~bit;
  if (name) {
    put('"');
    put(name);
    put('"');
    put(':');
  }
}

void JsonOut::beginObject(FlashText name) {
  item(name);
  put('{');
  depth_++;
  empty_ |= (uint16_t)(1u << depth_);
}

void JsonOut::endObject() {
  if (depth_ > 0) depth_--;
  put('}');
}

void JsonOut::beginArray(FlashText name) {
  item(name);
  put('[');
  depth_++;
  empty_ |= (uint16_t)(1u << depth_);
}

void JsonOut::endArray() {
  if (depth_ > 0) depth_--;
  put(']');
}

void JsonOut::text(FlashText name, const char* value) {
  item(name);
  put('"');
  if (value) putEscaped(value);
  put('"');
}

void JsonOut::text(FlashText name, FlashText value) {
  item(name);
  put('"');
  if (value) put(value);
  put('"');
}

void JsonOut::number(FlashText name, long value) {
  item(name);
  char digits[24];
  formatText(digits, sizeof(digits), "%ld", value);
  put(digits);
}

void JsonOut::unsignedNumber(FlashText name, unsigned long value) {
  item(name);
  char digits[24];
  formatText(digits, sizeof(digits), "%lu", value);
  put(digits);
}

void JsonOut::boolean(FlashText name, bool value) {
  item(name);
  put(value ? F("true") : F("false"));
}

void JsonOut::null(FlashText name) {
  item(name);
  put(F("null"));
}

void JsonOut::decimal(FlashText name, float value) {
  if (isnan(value)) {
    null(name);
    return;
  }
  item(name);
  long scaled = lroundf(value * 10000.0f);
  char digits[16];
  unsigned long whole = (unsigned long)(scaled < 0 ? -scaled : scaled);
  int length = formatText(digits, sizeof(digits), "%s%lu.%04lu", scaled < 0 ? "-" : "", whole / 10000, whole % 10000);
  while (length > 0 && digits[length - 1] == '0') digits[--length] = '\0';  // 17.3850 is 17.385
  if (length > 0 && digits[length - 1] == '.') digits[--length] = '\0';      // 78.0000 is 78
  put(digits);
}
