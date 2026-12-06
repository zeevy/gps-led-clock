/**
 * @file Button.cpp
 * @brief The one button (see Button.h)
 *
 * @license MIT
 */

#include "Button.h"

static const uint32_t HOLD_2S_MS = 2000;
static const uint32_t HOLD_5S_MS = 5000;
static const uint32_t HOLD_10S_MS = 10000;

ButtonEvent Button::update(bool pressed, uint32_t nowMs) {
  if (pressed != raw_) {
    raw_ = pressed;
    rawChangedMs_ = nowMs;
  }

  // The level counts once it stayed the same for BUTTON_DEBOUNCE_MS
  if (raw_ != down_ && nowMs - rawChangedMs_ >= BUTTON_DEBOUNCE_MS) {
    down_ = raw_;
    if (down_) {
      downMs_ = nowMs;
      heldStep_ = 0;
      return BUTTON_DOWN;
    }
    uint32_t heldMs = nowMs - downMs_;
    if (heldMs < BUTTON_SHORT_MAX_MS) return BUTTON_SHORT_PRESS;
    if (heldMs < HOLD_2S_MS) return BUTTON_NONE;
    if (heldMs < HOLD_5S_MS) return BUTTON_HOLD_2S;
    if (heldMs < HOLD_10S_MS) return BUTTON_HOLD_5S;
    return BUTTON_HOLD_10S;
  }

  if (down_) {
    uint32_t heldMs = nowMs - downMs_;
    if (heldStep_ == 0 && heldMs >= HOLD_2S_MS) {
      heldStep_ = 1;
      return BUTTON_HELD_2S;
    }
    if (heldStep_ == 1 && heldMs >= HOLD_5S_MS) {
      heldStep_ = 2;
      return BUTTON_HELD_5S;
    }
    if (heldStep_ == 2 && heldMs >= HOLD_10S_MS) {
      heldStep_ = 3;
      return BUTTON_HELD_10S;
    }
  }
  return BUTTON_NONE;
}
