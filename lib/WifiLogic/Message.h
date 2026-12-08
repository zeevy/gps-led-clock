/**
 * @file Message.h
 * @brief The message from the web UI, and typed text cleaned for the matrix font, with no
 * hardware (tested on the PC)
 *
 * A message beeps once and scrolls once, or again every MESSAGE_GAP_MS with the time
 * in between until its minutes have passed. A new message takes the place of the old
 * one. A scroll that an alarm or a reminder cuts short does not count: it scrolls
 * again after them.
 *
 * @license MIT
 */

#ifndef MESSAGE_H
#define MESSAGE_H

#include <stddef.h>
#include <stdint.h>

#include "Reminders.h"

/**
 * @brief Copies text with only what the 5x7 font can show: printable ASCII. Curly quotes,
 * dashes, the ellipsis and the no-break space from a phone keyboard become plain ASCII,
 * and other characters are dropped.
 * @return the length of the whole cleaned text; more than size - 1 means it was cut short
 */
size_t fontSafeText(char* out, size_t size, const char* text);

/** @brief The time shows this long between two scrolls of a message */
const uint32_t MESSAGE_GAP_MS = 5000;

class Message {
 public:
  /** @brief A new message. text: 1 to 32 characters. minutes: 0 scrolls it once, else up to 60 */
  void show(const char* text, uint8_t minutes, uint32_t nowMs);

  /** @brief Stops the message */
  void stop() { text_[0] = '\0'; }

  /** @brief true while a message shows or waits to scroll again */
  bool showing() const { return text_[0] != '\0'; }

  const char* text() const { return text_; }

  /** @brief true when it should scroll now: at once the first time, then after the gap */
  bool due(uint32_t nowMs) const;

  /**
   * @brief Call when its scroll starts
   * @param beep set true the first time, to beep
   * @return the id to give to ended()
   */
  uint8_t started(bool* beep);

  /**
   * @brief Call when its scroll ends
   * @param id from started(). Another id means a new message came during the scroll.
   * @param cut true when an alarm or a reminder stopped the scroll early
   */
  void ended(uint8_t id, bool cut, uint32_t nowMs);

  /** @brief Seconds it still repeats, 0 when it scrolls once or the time has passed */
  uint16_t secondsLeft(uint32_t nowMs) const;

 private:
  char text_[REMINDER_TEXT_SIZE] = "";
  uint8_t id_ = 0;        // goes up with each new message
  bool beeped_ = false;
  bool waiting_ = false;  // a whole scroll ended at lastMs_: wait for the gap
  uint32_t startMs_ = 0;
  uint32_t forMs_ = 0;    // how long it repeats, 0: once
  uint32_t lastMs_ = 0;
};

#endif // MESSAGE_H
