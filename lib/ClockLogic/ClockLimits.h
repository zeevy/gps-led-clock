/**
 * @file ClockLimits.h
 * @brief The limits the clock, the web forms and Home Assistant share
 *
 * config.h includes this file. The brightness modes are macros, because src files
 * test BRIGHTNESS_MODE against them with #if.
 *
 * @license MIT
 */

#ifndef CLOCK_LIMITS_H
#define CLOCK_LIMITS_H

#include <stdint.h>

// The brightness modes: BRIGHTNESS_MODE in config.h and Settings::brightnessMode
#define BRIGHTNESS_HOURS  0  // low from the night start hour until the night end hour
#define BRIGHTNESS_SUN    1  // low from sunset to sunrise
#define BRIGHTNESS_LDR    2  // a light sensor sets it
const uint8_t BRIGHTNESS_MODES = 3;

const uint8_t BRIGHTNESS_MAX = 15;  // the MAX7219 has 16 steps, 0 to 15
const uint8_t LAST_HOUR = 23;
const uint8_t LAST_MINUTE = 59;

// An earlier date from the GPS means it has no time yet: without one it sends empty
// fields, read as 2000. A phone time and a ONCE reminder start from the same year.
const uint16_t FIRST_YEAR = 2024;
const uint16_t LAST_YEAR = 2135;  // secondsSince2000() counts to the end of 2135 in 32 bits

const uint32_t SECONDS_1970_TO_2000 = 946684800UL;

#endif // CLOCK_LIMITS_H
