/**
 * @file JsonOut.h
 * @brief Writes JSON by hand into a fixed buffer, with no JSON library (tested on the PC)
 *
 * The web UI replies (WebJson.h) and the Home Assistant messages (HomeAssistant.h) use it.
 *
 * The names are fixed texts, F("name"), so they stay in flash on the D1 mini. They are
 * written as they are, so a name must not hold a quote or a backslash.
 *
 * @license MIT
 */

#ifndef JSON_OUT_H
#define JSON_OUT_H

#include <stddef.h>
#include <stdint.h>

#include "FlashText.h"

/** @brief The lower-case hex digit for the low 4 bits of a value (one table for all files) */
char hexDigit(uint8_t value);

/** @brief Writes JSON into a buffer. ok() is false when it did not fit. */
class JsonOut {
 public:
  JsonOut(char* buffer, size_t size);

  /** @brief { at the top, or "name":{ inside an object, or { inside an array (name nullptr) */
  void beginObject(FlashText name = nullptr);
  void endObject();
  void beginArray(FlashText name);
  void endArray();

  // A value: "name":value inside an object, or value inside an array (name nullptr)
  void text(FlashText name, const char* value);
  /** @brief A fixed value, written as it is like a name */
  void text(FlashText name, FlashText value);
  void number(FlashText name, long value);
  /** @brief For UTC seconds, which pass the top of a 32 bit long in 2038 */
  void unsignedNumber(FlashText name, unsigned long value);
  void boolean(FlashText name, bool value);
  void null(FlashText name);
  /** @brief Up to 4 decimals, trailing zeros dropped, null for NAN */
  void decimal(FlashText name, float value);

  bool ok() const { return !overflow_; }
  size_t length() const { return length_; }
  /** @brief Bytes still free, the end of text not counted */
  size_t room() const { return length_ + 1 < size_ ? size_ - length_ - 1 : 0; }
  const char* json() const { return buffer_; }

 private:
  void put(char c);
  void put(const char* text);
  void put(FlashText text);
  void putEscaped(const char* text);
  void item(FlashText name);

  char* buffer_;
  size_t size_;
  size_t length_ = 0;
  bool overflow_ = false;
  uint8_t depth_ = 0;
  uint16_t empty_ = 0xFFFF;  // bit d: nothing written yet at depth d
};

#endif // JSON_OUT_H
