/**
 * @file TextWriter.h
 * @brief Builds a text in a buffer piece by piece, in place of snprintf
 *
 * On the Nano snprintf brings in about 1.5 KB of flash for a few short texts.
 * TextWriter never writes past the end of the buffer: a text that does not fit
 * is cut, and the buffer always ends with '\0'.
 *
 * @license MIT
 */

#ifndef TEXT_WRITER_H
#define TEXT_WRITER_H

#include <stddef.h>
#include <stdint.h>

class TextWriter {
 public:
  /** @param size the size of buf, with room for the '\0' */
  TextWriter(char* buf, size_t size);

  /** @brief Adds a text from an IN_FLASH table or a FLASH_TEXT() (see FlashTables.h) */
  void addFlash(const char* text);

  void addChar(char c);

  /** @brief Adds a number, with leading zeros up to minDigits: 7, or 07 with minDigits 2 */
  void addNumber(uint32_t value, uint8_t minDigits = 1);

 private:
  char* buf_;
  size_t size_;
  size_t length_ = 0;
};

#endif // TEXT_WRITER_H
