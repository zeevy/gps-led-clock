/**
 * @file LightSensor.cpp
 * @brief Matrix brightness from a light sensor reading (see LightSensor.h)
 *
 * @license MIT
 */

#include "LightSensor.h"

LightSensor::LightSensor(uint16_t dark, uint16_t bright, uint8_t low, uint8_t high)
    : dark_(dark), bright_(bright > dark ? bright : dark + 1), low_(low), high_(high > low ? high : low) {}

// The smoothed reading on the brightness scale, in eighths of a level above low
uint16_t LightSensor::eighthLevels() const {
  uint32_t dark = dark_ * 16UL;
  uint32_t bright = bright_ * 16UL;
  uint16_t top = 8 * (high_ - low_);
  if (averageTimes16_ <= dark) return 0;
  if (averageTimes16_ >= bright) return top;
  return (averageTimes16_ - dark) * top / (bright - dark);
}

uint8_t LightSensor::update(uint16_t reading) {
  if (reading > 1023) reading = 1023;
  if (!started_) {
    averageTimes16_ = reading * 16;
    level_ = low_ + (eighthLevels() + 4) / 8;
    started_ = true;
    return level_;
  }
  // Each reading moves the average 1/16 of the way to it. Read every 200 ms, a hand that
  // passes over the sensor does not change the level, and a hand held over it dims the
  // matrix one level at a time over about 10 seconds.
  averageTimes16_ = averageTimes16_ - averageTimes16_ / 16 + reading;

  // Change only when the light is 3/4 of a level away, then take the nearest level.
  // A light that stays near the middle between two levels keeps the one shown.
  int16_t eighths = eighthLevels();
  int16_t shown = 8 * (level_ - low_);
  if (eighths - shown >= 6 || shown - eighths >= 6) level_ = low_ + (eighths + 4) / 8;
  return level_;
}

void LightSensor::setRange(uint8_t low, uint8_t high) {
  if (high < low) high = low;
  if (low == low_ && high == high_) return;
  low_ = low;
  high_ = high;
  if (started_) level_ = low_ + (eighthLevels() + 4) / 8;  // the same light on the new scale
}
