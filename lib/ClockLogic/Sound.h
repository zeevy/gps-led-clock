/**
 * @file Sound.h
 * @brief Buzzer sounds as steps of tone and silence, played without blocking
 *
 * The player only says which frequency the buzzer should have now. The
 * board code turns that into a tone (board.h buzzerOn() and buzzerOff()).
 *
 * @license MIT
 */

#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

enum SoundId : uint8_t {
  SOUND_NONE,
  SOUND_ALARM,        // 4 short beeps and a pause, again and again until stopped
  SOUND_REMINDER,     // 2 beeps
  SOUND_CHIME,        // ding dong
  SOUND_MESSAGE,      // 1 beep
  SOUND_BEEP,         // 1 short click: let go now for a 2 s hold
  SOUND_DOUBLE_BEEP,  // 2 short clicks: let go now for a 5 s hold
};

/**
 * @class SoundPlayer
 * @brief Steps through a sound. Call update() often, for example every 1 ms.
 */
class SoundPlayer {
 public:
  /** @brief Starts a sound, in place of the one playing */
  void play(SoundId sound, uint32_t nowMs);

  /** @brief Stops the sound */
  void stop();

  /**
   * @brief Moves the sound on
   * @return true when the buzzer must change; frequency() gives the new tone
   */
  bool update(uint32_t nowMs);

  /** @brief The tone in Hz the buzzer should play now, 0 for silence */
  uint16_t frequency() const { return frequency_; }

  /** @brief The sound playing now, or SOUND_NONE */
  SoundId sound() const { return sound_; }

 private:
  void startStep(uint32_t nowMs);
  void setFrequency(uint16_t frequency);

  SoundId sound_ = SOUND_NONE;
  uint8_t step_ = 0;          // step number inside the sound
  uint32_t stepStartMs_ = 0;
  uint16_t stepMs_ = 0;       // length of the step playing now
  uint16_t frequency_ = 0;
  bool changed_ = false;      // frequency_ changed since the last update()
};

#endif // SOUND_H
