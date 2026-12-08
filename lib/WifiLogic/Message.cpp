/**
 * @file Message.cpp
 * @brief The message from the web UI (see Message.h)
 *
 * @license MIT
 */

#include "Message.h"

#include <string.h>

void Message::show(const char* text, uint8_t minutes, uint32_t nowMs) {
  strncpy(text_, text, sizeof(text_) - 1);
  text_[sizeof(text_) - 1] = '\0';
  id_++;
  beeped_ = false;
  waiting_ = false;
  startMs_ = nowMs;
  forMs_ = minutes * 60000UL;
}

bool Message::due(uint32_t nowMs) const {
  return showing() && (!waiting_ || nowMs - lastMs_ >= MESSAGE_GAP_MS);
}

uint8_t Message::started(bool* beep) {
  *beep = !beeped_;
  beeped_ = true;
  waiting_ = false;
  return id_;
}

void Message::ended(uint8_t id, bool cut, uint32_t nowMs) {
  if (id != id_ || !showing()) return;  // a new message came, or it was stopped
  if (cut) return;                       // not seen whole: it scrolls again after the alarm or reminder
  lastMs_ = nowMs;
  waiting_ = true;
  if (nowMs - startMs_ >= forMs_) stop();
}

uint16_t Message::secondsLeft(uint32_t nowMs) const {
  uint32_t gone = nowMs - startMs_;
  if (!showing() || gone >= forMs_) return 0;
  return (forMs_ - gone + 999) / 1000;
}

/**
 * What a character from a phone keyboard becomes, or nullptr to drop it. The page
 * keeps the same list in web/src/data/format.js.
 */
static const char* plainFor(uint32_t code) {
  switch (code) {
    case 0x00A0: return " ";    // no-break space
    case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032: return "'";
    case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033: return "\"";
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return "-";
    case 0x2026: return "...";
    default: return nullptr;
  }
}

size_t fontSafeText(char* out, size_t size, const char* text) {
  size_t length = 0;
  const unsigned char* p = (const unsigned char*)text;
  while (*p) {
    // Read one UTF-8 character. A broken one is one dropped byte.
    uint32_t code = *p;
    int more = code >= 0xF0 ? 3 : code >= 0xE0 ? 2 : code >= 0xC0 ? 1 : 0;
    if (more) code &= 0x3F >> more;
    p++;
    for (int i = 0; i < more; i++) {
      if ((*p & 0xC0) != 0x80) {
        code = 0xFFFFFFFF;
        break;
      }
      code = (code << 6) | (*p++ & 0x3F);
    }
    const char* add = nullptr;
    char single[2] = { 0, 0 };
    if (code >= 0x20 && code <= 0x7E) {
      single[0] = (char)code;
      add = single;
    } else {
      add = plainFor(code);
    }
    for (; add && *add; add++) {
      if (length + 1 < size) out[length] = *add;
      length++;
    }
  }
  if (size > 0) out[length < size ? length : size - 1] = '\0';
  return length;
}
