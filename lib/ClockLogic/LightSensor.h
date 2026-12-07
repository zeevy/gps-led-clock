/**
 * @file LightSensor.h
 * @brief Matrix brightness from a light sensor (LDR) reading, with no hardware (tested on the PC)
 *
 * The readings are smoothed, and the brightness changes only when the light moves
 * well past the middle between two levels, so a reading near that middle does not
 * make the matrix flicker.
 *
 * @license MIT
 */

#ifndef LIGHT_SENSOR_H
#define LIGHT_SENSOR_H

#include <stdint.h>

class LightSensor {
 public:
  /**
   * @param dark the reading in a dark room: the lowest brightness at or below it
   * @param bright the reading in daylight: the highest brightness at or above it
   * @param low the lowest brightness
   * @param high the highest brightness
   */
  LightSensor(uint16_t dark, uint16_t bright, uint8_t low, uint8_t high);

  /**
   * @brief Adds a reading (0 to 1023, more light gives a higher reading)
   * @return the brightness to show, low to high
   */
  uint8_t update(uint16_t reading);

  /** @brief New lowest and highest brightness, from the web UI. The next update() uses them. */
  void setRange(uint8_t low, uint8_t high);

 private:
  uint16_t dark_;
  uint16_t bright_;
  uint8_t low_;
  uint8_t high_;
  uint16_t averageTimes16_ = 0;  // the smoothed reading x 16, so no part is lost
  uint8_t level_ = 0;
  bool started_ = false;

  uint16_t eighthLevels() const;
};

#endif // LIGHT_SENSOR_H
