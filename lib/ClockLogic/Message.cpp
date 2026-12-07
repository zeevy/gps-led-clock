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
