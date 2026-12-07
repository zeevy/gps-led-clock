/**
 * @file Sun.cpp
 * @brief Sunrise, sunset and the saved position (see Sun.h)
 *
 * @license MIT
 */

#include "Sun.h"

#include <math.h>
#include <stdio.h>

static const float RADIANS_PER_DEGREE = 0.017453293f;
static const float DEGREES_PER_RADIAN = 57.29578f;
static const float COS_90_833 = -0.01453808f;  // the sun is 0.833 degrees below the horizon at sunrise
static const float SIN_OBLIQUITY = 0.3977147f;  // the tilt of the earth's axis, 23.4354 degrees in 2030

static float wrapDegrees(float degrees) {
  while (degrees >= 360.0f) degrees -= 360.0f;
  while (degrees < 0.0f) degrees += 360.0f;
  return degrees;
}

struct SunPosition {
  float sinDeclination;
  float cosDeclination;
  float equationOfTime;  // minutes
};

// Where the sun is at `fraction` of a day after 12:00 UTC of `day`.
// These are NOAA's formulas without the terms that change the time by less than
// 3 seconds, and with the slow changes over the years fixed at their 2030 values.
// That keeps the Nano build small; the PC test checks it against the full formulas.
static SunPosition sunPositionAt(uint16_t day, float fraction) {
  // The mean longitude grows by 0.98564736 degrees a day. Whole turns come out of
  // the whole days first: 0.98564736 x day = day - 0.01435264 x day, and day % 360
  // drops the whole turns of day.
  float meanLongitude = wrapDegrees(280.46646f + (day % 360) - 0.01435264f * day + 0.98564736f * fraction);
  // The mean anomaly grows 0.00004708 degrees a day slower than the mean longitude
  float meanAnomaly = (meanLongitude + 77.06265f - 0.00004708f * day) * RADIANS_PER_DEGREE;
  float sinM = sinf(meanAnomaly);
  float center = 1.914602f * sinM + 0.019993f * sinf(2 * meanAnomaly);
  float longitude = (meanLongitude + center - 0.00569f) * RADIANS_PER_DEGREE;

  SunPosition sun;
  sun.sinDeclination = SIN_OBLIQUITY * sinf(longitude);
  sun.cosDeclination = sqrtf(1 - sun.sinDeclination * sun.sinDeclination);

  // NOAA: y sin 2L - 2e sin M + 4ey sin M cos 2L - 0.5y^2 sin 4L, in minutes (x 4 x 180 / pi),
  // with y = 0.0430198 and e = 0.0166960. sin 4L is 2 sin 2L cos 2L.
  float twoL = 2 * meanLongitude * RADIANS_PER_DEGREE;
  float sin2L = sinf(twoL);
  float cos2L = cosf(twoL);
  sun.equationOfTime = sin2L * (9.859411f - 0.4241499f * cos2L) + sinM * (0.6584518f * cos2L - 7.652893f);
  return sun;
}

// Minutes from 00:00 UTC of the day to sunrise or sunset. Like the NOAA
// calculator it works it out at 00:00 UTC, then again at that time.
// @return SUN_RISES_AND_SETS, or the kind of day when the sun does not rise or set
static uint8_t riseOrSetUtc(bool rise, uint16_t day, float sinLatitude, float cosLatitude,
                            float longitude, float* minutes) {
  *minutes = 0;
  for (uint8_t pass = 0; pass < 2; pass++) {
    SunPosition sun = sunPositionAt(day, *minutes / 1440.0f - 0.5f);
    float cosHourAngle = (COS_90_833 - sinLatitude * sun.sinDeclination) / (cosLatitude * sun.cosDeclination);
    if (cosHourAngle > 1) return SUN_DOWN_ALL_DAY;
    if (cosHourAngle < -1) return SUN_UP_ALL_DAY;
    float hourAngle = acosf(cosHourAngle) * DEGREES_PER_RADIAN;
    if (!rise) hourAngle = -hourAngle;
    *minutes = 720 - 4 * (longitude + hourAngle) - sun.equationOfTime;
  }
  return SUN_RISES_AND_SETS;
}

SunTimes sunTimes(uint16_t day, float latitude, float longitude, int16_t utcOffsetMinutes) {
  float sinLatitude = sinf(latitude * RADIANS_PER_DEGREE);
  // fabsf: in float, cos(90 degrees) comes out a tiny bit below 0, which would turn the pole's summer into night
  float cosLatitude = fabsf(cosf(latitude * RADIANS_PER_DEGREE));
  SunTimes result = { SUN_RISES_AND_SETS, 0, 0 };
  for (uint8_t i = 0; i < 2; i++) {
    float utc;
    uint8_t kind = riseOrSetUtc(i == 0, day, sinLatitude, cosLatitude, longitude, &utc);
    if (kind != SUN_RISES_AND_SETS) {
      result.day = kind;
      return result;
    }
    // Round to a minute and wrap into the local day. 2880.5 keeps the cast above 0, so it rounds.
    int32_t local = (int32_t)(utc + 2880.5f) - 2880 + utcOffsetMinutes;
    local = ((local % 1440) + 1440) % 1440;
    if (i == 0) result.rise = local;
    else result.set = local;
  }
  return result;
}

bool sunIsDown(const SunTimes& sun, uint16_t minute) {
  if (sun.day == SUN_UP_ALL_DAY) return false;
  if (sun.day == SUN_DOWN_ALL_DAY) return true;
  if (sun.rise < sun.set) return minute < sun.rise || minute >= sun.set;
  return minute >= sun.set && minute < sun.rise;  // the daylight goes past local midnight
}

// The hour as shown: 0 to 23, or 1 to 12 in 12 hour time
static unsigned shownHour(uint16_t minutes, bool is24h) {
  unsigned hour = minutes / 60;
  if (!is24h) hour = (hour + 11) % 12 + 1;
  return hour;
}

void formatSunTimes(char* buf, size_t size, const SunTimes& sun, bool is24h) {
  if (sun.day != SUN_RISES_AND_SETS) {
    snprintf(buf, size, "SUN %s ALL DAY", sun.day == SUN_UP_ALL_DAY ? "UP" : "DOWN");
    return;
  }
  // 24 hour time has a leading 0 like the clock: 06:29. 12 hour time has none: 6:29
  unsigned riseHour = shownHour(sun.rise, is24h);
  unsigned setHour = shownHour(sun.set, is24h);
  snprintf(buf, size, "SUNRISE %s%u:%02u SUNSET %s%u:%02u", is24h && riseHour < 10 ? "0" : "", riseHour,
           (unsigned)(sun.rise % 60), is24h && setHour < 10 ? "0" : "", setHour, (unsigned)(sun.set % 60));
}

bool validPosition(float latitude, float longitude) {
  // A NAN fails every comparison, so it fails here
  if (!(fabsf(latitude) <= 90 && fabsf(longitude) <= 180)) return false;
  return latitude != 0 || longitude != 0;
}

bool movedOver1Km(float fromLatitude, float fromLongitude, float toLatitude, float toLongitude) {
  // Over 1 km the earth is flat enough: a degree of latitude is 111.2 km
  float north = (toLatitude - fromLatitude) * 111.2f;
  float eastDegrees = toLongitude - fromLongitude;
  if (eastDegrees > 180) eastDegrees -= 360;  // across the 180 degree line, the short way
  else if (eastDegrees < -180) eastDegrees += 360;
  float east = eastDegrees * 111.2f * cosf(fromLatitude * RADIANS_PER_DEGREE);
  return north * north + east * east > 1.0f;
}
