/**
 * @file WebSession.h
 * @brief Who is signed in to the web UI: the session slots and the cookie (tested on the PC)
 *
 * The right PIN opens a session: 128 random bits as 32 hex digits, sent back as the
 * cookie gcsid. Up to 4 browsers stay signed in, each for 30 minutes. A fifth sign in
 * ends the oldest one. A new PIN ends them all.
 *
 * The session cookie follows the owner's tef668x project (MIT).
 *
 * @license MIT
 */

#ifndef WEB_SESSION_H
#define WEB_SESSION_H

#include <stddef.h>
#include <stdint.h>

#include "FlashText.h"

const uint32_t WEB_SESSION_MS = 30 * 60 * 1000UL;  // a sign in lasts 30 minutes
const uint8_t WEB_SESSIONS = 4;                    // browsers signed in at the same time
const uint8_t WEB_SESSION_TOKEN_LENGTH = 32;
const size_t WEB_SESSION_COOKIE_SIZE = 96;  // room for the Set-Cookie text of a new session

/** @brief The Set-Cookie text that ends the session in the browser */
FlashText webSessionEndCookie();

class WebSessions {
 public:
  /** @brief Ends the sessions that ran out. true when one is still open. */
  bool anyOpen(uint32_t nowMs);

  /**
   * @brief true when the Cookie header holds an open session
   * @param cookieHeader the whole Cookie header, nullptr when the request has none
   */
  bool isIn(const char* cookieHeader, uint32_t nowMs);

  /**
   * @brief Opens a session in a free slot, else in place of the oldest one
   * @param random 4 random numbers for the token
   * @param setCookie gets the Set-Cookie text, WEB_SESSION_COOKIE_SIZE bytes
   */
  void open(const uint32_t random[4], uint32_t nowMs, char* setCookie, size_t size);

  /** @brief Ends the session in the Cookie header, for a sign out. Nothing for no session. */
  void end(const char* cookieHeader, uint32_t nowMs);
  /** @brief Ends every session, after a new PIN */
  void endAll();

 private:
  /** @brief The slot of the session in the Cookie header, -1 for none */
  int8_t find(const char* cookieHeader, uint32_t nowMs);
  struct Slot {
    char token[WEB_SESSION_TOKEN_LENGTH + 1];  // empty when the slot is free
    uint32_t startMs;
  };
  Slot slots_[WEB_SESSIONS] = {};
};

#endif // WEB_SESSION_H
