/**
 * @file WebSession.cpp
 * @brief The web UI sessions (see WebSession.h)
 *
 * @license MIT
 */

#include "WebSession.h"

#include <stdio.h>
#include <string.h>

static const char COOKIE_AFTER_ANOTHER[] = "; gcsid=";
static const char* const COOKIE_NAME = COOKIE_AFTER_ANOTHER + 2;
FlashText webSessionEndCookie() { return F("gcsid=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict"); }

static bool sameBytes(const char* a, const char* b, size_t length) {
  uint8_t differ = 0;  // every byte is compared, so the time does not tell how much was right
  for (size_t i = 0; i < length; i++) differ |= (uint8_t)(a[i] ^ b[i]);
  return differ == 0;
}

bool WebSessions::anyOpen(uint32_t nowMs) {
  bool any = false;
  for (Slot& slot : slots_) {
    if (slot.token[0] != '\0' && nowMs - slot.startMs >= WEB_SESSION_MS) slot.token[0] = '\0';
    any = any || slot.token[0] != '\0';
  }
  return any;
}

bool WebSessions::isIn(const char* cookieHeader, uint32_t nowMs) { return find(cookieHeader, nowMs) >= 0; }

void WebSessions::end(const char* cookieHeader, uint32_t nowMs) {
  int8_t slot = find(cookieHeader, nowMs);
  if (slot >= 0) slots_[slot].token[0] = '\0';
}

int8_t WebSessions::find(const char* cookieHeader, uint32_t nowMs) {
  if (!anyOpen(nowMs) || cookieHeader == nullptr) return -1;
  const size_t nameLength = sizeof(COOKIE_AFTER_ANOTHER) - 3;
  // The name at the start or after a "; ", so a cookie named xgcsid is not taken for ours
  const char* token = nullptr;
  if (strncmp(cookieHeader, COOKIE_NAME, nameLength) == 0) {
    token = cookieHeader + nameLength;
  } else {
    const char* at = strstr(cookieHeader, COOKIE_AFTER_ANOTHER);
    if (at == nullptr || at == cookieHeader) return -1;  // a header that starts with "; " is not ours
    token = at + 2 + nameLength;
  }
  const char* end = strchr(token, ';');
  size_t length = end ? (size_t)(end - token) : strlen(token);
  if (length != WEB_SESSION_TOKEN_LENGTH) return -1;
  int8_t found = -1;
  for (uint8_t i = 0; i < WEB_SESSIONS; i++) {
    // Every slot is compared, so the time does not tell which one matched
    bool same = slots_[i].token[0] != '\0' && sameBytes(token, slots_[i].token, WEB_SESSION_TOKEN_LENGTH);
    found = same ? (int8_t)i : found;
  }
  return found;
}

void WebSessions::open(const uint32_t random[4], uint32_t nowMs, char* setCookie, size_t size) {
  Slot* chosen = &slots_[0];  // a free slot, else the oldest
  for (Slot& slot : slots_) {
    if (slot.token[0] == '\0') {
      chosen = &slot;
      break;
    }
    if (nowMs - slot.startMs > nowMs - chosen->startMs) chosen = &slot;
  }
  formatText(chosen->token, sizeof(chosen->token), "%08lx%08lx%08lx%08lx", (unsigned long)random[0],
           (unsigned long)random[1], (unsigned long)random[2], (unsigned long)random[3]);
  chosen->startMs = nowMs;
  formatText(setCookie, size, "%s%s; Path=/; Max-Age=%lu; HttpOnly; SameSite=Strict", COOKIE_NAME, chosen->token,
           (unsigned long)(WEB_SESSION_MS / 1000));
}

void WebSessions::endAll() {
  for (Slot& slot : slots_) slot.token[0] = '\0';
}
