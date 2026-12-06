/**
 * @file Button.h
 * @brief The one button: debounce, short press and holds, with no hardware
 *
 * A press is read when the button is let go. While it is held, the HELD
 * events tell when a hold time is reached, so the clock can beep.
 *
 * @license MIT
 */

#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>

enum ButtonEvent : uint8_t {
  BUTTON_NONE,
  BUTTON_DOWN,         // just pressed
  BUTTON_HELD_2S,      // still pressed after 2 s
  BUTTON_HELD_5S,      // still pressed after 5 s
  BUTTON_HELD_10S,     // still pressed after 10 s
  BUTTON_SHORT_PRESS,  // let go in under 1 s
  BUTTON_HOLD_2S,      // let go after 2 to 5 s
  BUTTON_HOLD_5S,      // let go after 5 to 10 s
  BUTTON_HOLD_10S,     // let go after 10 s or more
};

const uint32_t BUTTON_DEBOUNCE_MS = 30;    // the contacts bounce for a few ms
const uint32_t BUTTON_SHORT_MAX_MS = 1000;  // let go between 1 and 2 s does nothing

/**
 * @class Button
 * @brief Turns the raw pin level into button events
 */
class Button {
 public:
  /**
   * @param pressed true while the button is down (the pin reads LOW)
   * @param nowMs millis()
   * @return one event, or BUTTON_NONE
   */
  ButtonEvent update(bool pressed, uint32_t nowMs);

  /** @brief true while the button is down, after debounce */
  bool isDown() const { return down_; }

 private:
  bool raw_ = false;            // the last raw level
  uint32_t rawChangedMs_ = 0;   // when the raw level last changed
  bool down_ = false;           // the debounced level
  uint32_t downMs_ = 0;         // when the debounced press started
  uint8_t heldStep_ = 0;        // 0 to 3: how many of the 2, 5 and 10 s marks were sent
};

#endif // BUTTON_H
