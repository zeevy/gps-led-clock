/**
 * @file Sound.cpp
 * @brief Buzzer sounds (see Sound.h)
 *
 * A passive buzzer is loudest at about 2 to 4 kHz, so the alarm and the
 * clicks use that range. The chime is lower and softer.
 *
 * @license MIT
 */

#include "Sound.h"

#include "FlashTables.h"

struct ToneStep {
  uint16_t frequency;  // Hz, 0 for silence
  uint16_t ms;
};

static const ToneStep STEPS[] IN_FLASH = {
  // SOUND_ALARM, from 0: 4 beeps and a pause
  {2700, 100}, {0, 100}, {2700, 100}, {0, 100}, {2700, 100}, {0, 100}, {2700, 100}, {0, 600},
  // SOUND_REMINDER, from 8
  {2000, 150}, {0, 100}, {2000, 150},
  // SOUND_CHIME, from 11: G6 then E6
  {1568, 300}, {1319, 500},
  // SOUND_MESSAGE, from 13
  {2400, 120},
  // SOUND_BEEP, from 14
  {3000, 60},
  // SOUND_DOUBLE_BEEP, from 15
  {3000, 60}, {0, 80}, {3000, 60},
};

struct SoundSteps {
  uint8_t first;  // index in STEPS
  uint8_t count;
};

// In SoundId order
static const SoundSteps SOUNDS[] IN_FLASH = {
  {0, 0},   // SOUND_NONE
  {0, 8},   // SOUND_ALARM
  {8, 3},   // SOUND_REMINDER
  {11, 2},  // SOUND_CHIME
  {13, 1},  // SOUND_MESSAGE
  {14, 1},  // SOUND_BEEP
  {15, 3},  // SOUND_DOUBLE_BEEP
};

static SoundSteps stepsOf(SoundId sound) {
  SoundSteps steps;
  copyFromFlash(&steps, &SOUNDS[sound], sizeof(steps));
  return steps;
}

void SoundPlayer::setFrequency(uint16_t frequency) {
  if (frequency != frequency_) {
    frequency_ = frequency;
    changed_ = true;
  }
}

void SoundPlayer::startStep(uint32_t nowMs) {
  ToneStep step;
  copyFromFlash(&step, &STEPS[stepsOf(sound_).first + step_], sizeof(step));
  stepStartMs_ = nowMs;
  stepMs_ = step.ms;
  setFrequency(step.frequency);
}

void SoundPlayer::play(SoundId sound, uint32_t nowMs) {
  sound_ = sound;
  step_ = 0;
  if (sound == SOUND_NONE) {
    setFrequency(0);
    return;
  }
  startStep(nowMs);
}

void SoundPlayer::stop() {
  sound_ = SOUND_NONE;
  setFrequency(0);
}

bool SoundPlayer::update(uint32_t nowMs) {
  if (sound_ != SOUND_NONE && nowMs - stepStartMs_ >= stepMs_) {
    step_++;
    if (step_ < stepsOf(sound_).count) {
      startStep(nowMs);
    } else if (sound_ == SOUND_ALARM) {
      step_ = 0;  // the alarm repeats until stopped
      startStep(nowMs);
    } else {
      stop();
    }
  }

  bool changed = changed_;
  changed_ = false;
  return changed;
}
