/**
 * @file AccessPin.cpp
 * @brief The web PIN and its gate (see AccessPin.h)
 *
 * @license MIT
 */

#include "AccessPin.h"

#include <stddef.h>

void accessPinFormat(uint32_t pin, char* out) {
  pin %= ACCESS_PIN_MODULUS;
  for (int i = ACCESS_PIN_DIGITS - 1; i >= 0; i--) {
    out[i] = (char)('0' + pin % 10);
    pin /= 10;
  }
  out[ACCESS_PIN_DIGITS] = '\0';
}

bool accessPinParse(const char* text, uint32_t* out) {
  if (text == nullptr) return false;
  uint32_t value = 0;
  uint8_t i = 0;
  for (; i < ACCESS_PIN_DIGITS; i++) {
    if (text[i] < '0' || text[i] > '9') return false;
    value = value * 10 + (uint32_t)(text[i] - '0');
  }
  if (text[i] != '\0') return false;
  *out = value;
  return true;
}

uint32_t accessPinFromRandom(uint32_t random) {
  return random % ACCESS_PIN_MODULUS;
}

void AccessPinGate::reset() {
  wrong = 0;
  locks = 0;
  locked = false;
  lockStartMs = 0;
  lockMs = 0;
}

bool AccessPinGate::isLocked(uint32_t nowMs) const {
  // Time since the lock, not a signed compare with its end: a lock nobody tried after
  // would come back 24.9 days later, when the difference turns negative
  return locked && nowMs - lockStartMs < lockMs;
}

uint32_t AccessPinGate::retryAfterMs(uint32_t nowMs) const {
  return isLocked(nowMs) ? lockMs - (nowMs - lockStartMs) : 0;
}

bool AccessPinGate::check(uint32_t expected, uint32_t given, uint32_t nowMs) {
  if (isLocked(nowMs)) return false;
  if (locked) {  // the lock ran out: a clean count, but the next lock is longer
    wrong = 0;
    locked = false;
  }
  if (expected == given) {
    reset();
    return true;
  }
  if (wrong < 255) wrong++;
  if (wrong >= ACCESS_PIN_MAX_TRIES) {
    lockMs = ACCESS_PIN_LOCK_MS;
    for (uint8_t i = 0; i < locks && lockMs < ACCESS_PIN_LOCK_MAX_MS; i++) lockMs *= 2;
    if (lockMs > ACCESS_PIN_LOCK_MAX_MS) lockMs = ACCESS_PIN_LOCK_MAX_MS;
    if (locks < 255) locks++;
    locked = true;
    lockStartMs = nowMs;
  }
  return false;
}

AccessPinTry accessPinTry(AccessPinGate& gate, uint32_t expected, const char* text, uint32_t nowMs) {
  if (gate.isLocked(nowMs)) return PIN_LOCKED;
  uint32_t given = 0;
  bool digits = accessPinParse(text, &given);
  if (!digits || expected >= ACCESS_PIN_MODULUS) given = expected + 1;  // counted as a wrong try
  bool right = gate.check(expected, given, nowMs);
  if (!digits) return PIN_NOT_6_DIGITS;
  return right ? PIN_RIGHT : PIN_WRONG;
}
