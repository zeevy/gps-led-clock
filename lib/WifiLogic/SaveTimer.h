/**
 * @file SaveTimer.h
 * @brief When the settings are written to the flash (tested on the PC)
 *
 * A change from the web page, the setup page or Improv is saved 3 s after the last one,
 * so a burst of changes writes the flash once. A change from Home Assistant is saved
 * 30 minutes after the first one that waits, so an automation that changes the brightness
 * often writes the flash at most 48 times a day. Each write erases the D1 mini flash
 * sector, which wears it. A power cut inside those 30 minutes loses the change, and Home
 * Assistant then shows the saved value. A write that fails is tried again a minute later,
 * and counted for the System screen.
 *
 * @license MIT
 */

#ifndef SAVE_TIMER_H
#define SAVE_TIMER_H

#include <stdint.h>

const uint32_t SAVE_AFTER_MS = 3000;                 // after the last change from a page
const uint32_t SAVE_HA_AFTER_MS = 30 * 60 * 1000UL;  // after the first change from Home Assistant
const uint32_t SAVE_RETRY_MS = 60 * 1000UL;          // after a write that failed

class SaveTimer {
 public:
  /** @brief A change from a page: saved SAVE_AFTER_MS after the last one */
  void changed(uint32_t nowMs);

  /** @brief A change from Home Assistant: saved SAVE_HA_AFTER_MS after the first one, or sooner with a page change */
  void changedByHa(uint32_t nowMs);

  /** @brief A change waits to be saved */
  bool waiting() const { return waiting_; }

  /** @brief A change waits and its time has come */
  bool due(uint32_t nowMs) const { return waiting_ && (int32_t)(nowMs - dueMs_) >= 0; }

  /** @brief The result of a write. A failed one waits SAVE_RETRY_MS. */
  void saved(bool ok, uint32_t nowMs);

  /** @brief The last write failed, and the change still waits */
  bool failing() const { return failing_; }

  /** @brief Writes that failed since the start */
  uint16_t failures() const { return failures_; }

 private:
  void waitUntil(uint32_t dueMs);

  bool waiting_ = false;
  bool failing_ = false;
  uint16_t failures_ = 0;
  uint32_t dueMs_ = 0;
};

#endif // SAVE_TIMER_H
