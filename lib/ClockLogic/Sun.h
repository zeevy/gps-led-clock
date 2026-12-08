/**
 * @file Sun.h
 * @brief Sunrise, sunset and the saved position, with no hardware (tested on the PC)
 *
 * The sun maths follows the NOAA solar calculator (https://gml.noaa.gov/grad/solcalc/),
 * in float. A float keeps only about 7 digits, so whole days and the part of a day
 * are kept apart.
 *
 * @license MIT
 */

#ifndef SUN_H
#define SUN_H

#include <stddef.h>
#include <stdint.h>

enum SunDay : uint8_t { SUN_RISES_AND_SETS, SUN_UP_ALL_DAY, SUN_DOWN_ALL_DAY };

/** @brief Sunrise and sunset of one day */
struct SunTimes {
  uint8_t day;    // SUN_RISES_AND_SETS, SUN_UP_ALL_DAY or SUN_DOWN_ALL_DAY
  uint16_t rise;  // minutes from local midnight, 0 to 1439. Only with SUN_RISES_AND_SETS
  uint16_t set;
};

/**
 * @brief Sunrise and sunset of a day
 * @param day local day from 2000-01-01
 * @param latitude degrees, north is positive
 * @param longitude degrees, east is positive
 * @param utcOffsetMinutes the time zone, for example 330 for India
 */
SunTimes sunTimes(uint16_t day, float latitude, float longitude, int16_t utcOffsetMinutes);

/** @brief true from sunset until sunrise. minute: minutes from local midnight */
bool sunIsDown(const SunTimes& sun, uint16_t minute);

/** @brief Writes "SUNRISE 06:29 SUNSET 17:52" (12 hour: "SUNRISE 06:29 SUNSET 05:52"), "SUN UP ALL DAY" or "SUN DOWN ALL DAY" */
void formatSunTimes(char* buf, size_t size, const SunTimes& sun, bool is24h);

/** @brief false for a blank stored position (it reads as NAN), a value out of range, or exactly 0, 0 */
bool validPosition(float latitude, float longitude);

/** @brief true when two positions are more than 1 km apart */
bool movedOver1Km(float fromLatitude, float fromLongitude, float toLatitude, float toLongitude);

#endif // SUN_H
