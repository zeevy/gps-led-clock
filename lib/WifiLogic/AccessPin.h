/**
 * @file AccessPin.h
 * @brief The 6 digit web PIN and the gate that slows down wrong guesses (tested on the PC)
 *
 * Every change in the web UI needs the PIN. The first PIN is random and scrolls on the
 * matrix, so only someone at the clock learns it. After 5 wrong PINs the gate refuses
 * every try for 60 seconds. One gate for all clients: a home clock has few users, and a
 * gate per address is easy to get round by changing the address.
 *
 * Taken from the owner's tef668x project (MIT), without its panel editor.
 *
 * @license MIT
 */

#ifndef ACCESS_PIN_H
#define ACCESS_PIN_H

#include <stdint.h>

const uint8_t ACCESS_PIN_DIGITS = 6;
const uint32_t ACCESS_PIN_MODULUS = 1000000UL;  // PINs are 0 to 999999
const uint8_t ACCESS_PIN_MAX_TRIES = 5;          // wrong tries before the gate locks
const uint32_t ACCESS_PIN_LOCK_MS = 60000UL;     // how long the first lock lasts
const uint32_t ACCESS_PIN_LOCK_MAX_MS = 3600000UL;  // each lock in a row is twice as long, up to this

/** @brief "004217" for 4217. out needs ACCESS_PIN_DIGITS + 1 bytes. */
void accessPinFormat(uint32_t pin, char* out);

/** @brief true for exactly 6 digits */
bool accessPinParse(const char* text, uint32_t* out);

/** @brief A random PIN, 0 to 999999, from a random number */
uint32_t accessPinFromRandom(uint32_t random);

/** @brief Counts wrong tries. All zero is an open gate. */
struct AccessPinGate {
  uint8_t wrong = 0;          // wrong tries since the last right one or the last lock
  uint8_t locks = 0;          // locks since the last right PIN
  bool locked = false;        // lockStartMs and lockMs mean something
  uint32_t lockStartMs = 0;
  uint32_t lockMs = 0;

  /** @brief Forgets the wrong tries and the locks */
  void reset();

  /** @brief true while it refuses every try. Right across the millis() wrap. */
  bool isLocked(uint32_t nowMs) const;

  /** @brief Milliseconds until it opens again, 0 when open */
  uint32_t retryAfterMs(uint32_t nowMs) const;

  /**
   * @brief Checks one try and counts it
   * @return true for the right PIN. Always false while locked, and then the try is not
   * counted, so tries during the lock do not make it longer.
   */
  bool check(uint32_t expected, uint32_t given, uint32_t nowMs);
};

/** @brief How one typed PIN went */
enum AccessPinTry : uint8_t { PIN_RIGHT, PIN_NOT_6_DIGITS, PIN_WRONG, PIN_LOCKED };

/**
 * @brief Checks a typed PIN and counts it, for the sign in, a PIN change and the setup
 * page. A text that is not 6 digits counts as a wrong try too, or the length check would
 * be a free guess. While locked nothing is counted.
 * @param expected the PIN, or a value of ACCESS_PIN_MODULUS or more when there is none yet,
 * which nothing matches
 */
AccessPinTry accessPinTry(AccessPinGate& gate, uint32_t expected, const char* text, uint32_t nowMs);

#endif // ACCESS_PIN_H
