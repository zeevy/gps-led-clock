/**
 * @file SaveTimer.cpp
 * @brief When the settings are written to the flash (see SaveTimer.h)
 *
 * @license MIT
 */

#include "SaveTimer.h"

void SaveTimer::waitUntil(uint32_t dueMs) {
  waiting_ = true;
  dueMs_ = dueMs;
}

void SaveTimer::changed(uint32_t nowMs) {
  waitUntil(nowMs + SAVE_AFTER_MS);
}

void SaveTimer::changedByHa(uint32_t nowMs) {
  if (!waiting_) waitUntil(nowMs + SAVE_HA_AFTER_MS);  // a change that waits keeps its time
}

void SaveTimer::saved(bool ok, uint32_t nowMs) {
  failing_ = !ok;
  if (ok) {
    waiting_ = false;
    return;
  }
  if (failures_ < UINT16_MAX) failures_++;
  waitUntil(nowMs + SAVE_RETRY_MS);
}
