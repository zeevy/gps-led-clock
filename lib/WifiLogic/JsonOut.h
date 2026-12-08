/**
 * @file JsonOut.h
 * @brief Writes JSON by hand into a fixed buffer, with no JSON library (tested on the PC)
 *
 * The web UI replies (WebJson.h) and the Home Assistant messages (HomeAssistant.h) use it.
 *
 * @license MIT
 */

#ifndef JSON_OUT_H
#define JSON_OUT_H

#include <stddef.h>
#include <stdint.h>

/** @brief The lower-case hex digit for the low 4 bits of a value (one table for all files) */
char hexDigit(uint8_t value);

/** @brief Writes JSON into a buffer. ok() is false when it did not fit. */
class JsonOut {
 public:
  JsonOut(char* buffer, size_t size);

  /** @brief { at the top, or "name":{ inside an object, or { inside an array (name nullptr) */
  void beginObject(const char* name = nullptr);
  void endObject();
  void beginArray(const char* name);
  void endArray();

  // A value: "name":value inside an object, or value inside an array (name nullptr)
  void text(const char* name, const char* value);
  void number(const char* name, long value);
  /** @brief For UTC seconds, which pass the top of a 32 bit long in 2038 */
  void unsignedNumber(const char* name, unsigned long value);
  void boolean(const char* name, bool value);
  void null(const char* name);
  /** @brief Up to 4 decimals, trailing zeros dropped, null for NAN */
  void decimal(const char* name, float value);

  bool ok() const { return !overflow_; }
  size_t length() const { return length_; }
  /** @brief Bytes still free, the end of text not counted */
  size_t room() const { return length_ + 1 < size_ ? size_ - length_ - 1 : 0; }
  const char* json() const { return buffer_; }

 private:
  void put(char c);
  void put(const char* text);
  void putEscaped(const char* text);
  void item(const char* name);

  char* buffer_;
  size_t size_;
  size_t length_ = 0;
  bool overflow_ = false;
  uint8_t depth_ = 0;
  uint16_t empty_ = 0xFFFF;  // bit d: nothing written yet at depth d
};

#endif // JSON_OUT_H
