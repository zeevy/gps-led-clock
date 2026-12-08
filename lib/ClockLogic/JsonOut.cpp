/**
 * @file JsonOut.cpp
 * @brief The JSON writer (see JsonOut.h)
 *
 * @license MIT
 */

#include "JsonOut.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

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

void JsonOut::put(const char* text) {
  while (*text) put(*text++);
}

void JsonOut::putEscaped(const char* text) {
  static const char HEX_DIGITS[] = "0123456789abcdef";
  for (; *text; text++) {
    unsigned char c = (unsigned char)*text;
    if (c == '"' || c == '\\') {
      put('\\');
      put((char)c);
    } else if (c < 0x20) {
      put("\\u00");
      put(HEX_DIGITS[c >> 4]);
      put(HEX_DIGITS[c & 0x0F]);
    } else {
      put((char)c);  // UTF-8 bytes as they are
    }
  }
}

void JsonOut::item(const char* name) {
  uint16_t bit = (uint16_t)(1u << depth_);
  if (!(empty_ & bit)) put(',');
  empty_ &= (uint16_t)~bit;
  if (name) {
    put('"');
    putEscaped(name);
    put("\":");
  }
}

void JsonOut::beginObject(const char* name) {
  item(name);
  put('{');
  depth_++;
  empty_ |= (uint16_t)(1u << depth_);
}

void JsonOut::endObject() {
  if (depth_ > 0) depth_--;
  put('}');
}

void JsonOut::beginArray(const char* name) {
  item(name);
  put('[');
  depth_++;
  empty_ |= (uint16_t)(1u << depth_);
}

void JsonOut::endArray() {
  if (depth_ > 0) depth_--;
  put(']');
}

void JsonOut::text(const char* name, const char* value) {
  item(name);
  put('"');
  putEscaped(value ? value : "");
  put('"');
}

void JsonOut::number(const char* name, long value) {
  item(name);
  char digits[24];
  snprintf(digits, sizeof(digits), "%ld", value);
  put(digits);
}
