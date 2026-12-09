/**
 * @file LogMask.cpp
 * @brief The mask for secrets in the serial log (see LogMask.h)
 *
 * @license MIT
 */

#include "LogMask.h"

#include <string.h>

void maskSecrets(const char* text, void (*out)(const char* piece, size_t length, bool hide)) {
  const char* plain = text;  // the start of the text not given out yet
  const char* p = text;
  while (*p) {
    const char* digits = nullptr;
    if (p == text || p[-1] == ' ') {
      if (strncmp(p, "PIN ", 4) == 0) digits = p + 4;
      else if (strncmp(p, "PASSWORD ", 9) == 0) digits = p + 9;
    }
    if (!digits) {
      p++;
      continue;
    }
    const char* digitsEnd = digits;
    while (*digitsEnd >= '0' && *digitsEnd <= '9') digitsEnd++;
    out(plain, (size_t)(digits - plain), false);
    if (digitsEnd > digits) out(digits, (size_t)(digitsEnd - digits), true);
    plain = p = digitsEnd;
  }
  if (p > plain) out(plain, (size_t)(p - plain), false);
}
