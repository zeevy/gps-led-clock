/**
 * @file FlashText.cpp
 * @brief Reads fixed texts with the _P calls (see FlashText.h)
 *
 * @license MIT
 */

#include "FlashText.h"

#include <string.h>

#if !defined(ARDUINO)
#define strcmp_P strcmp
#define strncpy_P strncpy
#endif

bool sameText(const char* text, FlashText fixed) { return strcmp_P(text, flashAddress(fixed)) == 0; }

void copyText(char* out, size_t size, FlashText text) {
  if (size == 0) return;
  strncpy_P(out, flashAddress(text), size - 1);
  out[size - 1] = '\0';
}
