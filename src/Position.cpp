/**
 * @file Position.cpp
 * @brief The saved GPS position and today's sunrise and sunset
 * @license MIT
 */

#include "Position.h"

#if USE_SUN

#include <Arduino.h>

#include "ClockApi.h"
#include "ClockTime.h"
#include "Gps.h"
#include "Storage.h"

#if HAS_WIFI
#include <Settings.h>
#include <TimeZone.h>
#endif

static Position savedPosition = { NAN, NAN };  // The saved GPS position. NAN until the GPS had a fix once
static uint16_t sunDay = NO_DAY;       // The local day of sunToday. NO_DAY: work it out again
static SunTimes sunToday;

void loadPosition() {
  readPosition(&savedPosition);
}

/**
 * Indoors with no fix, the sun times use the saved position. Saving only on a real move
 * keeps the EEPROM writes rare.
 */
void updatePosition() {
  float latitude, longitude;
  if (!gpsTakePosition(&latitude, &longitude) || !validPosition(latitude, longitude)) return;
  if (validPosition(savedPosition.latitude, savedPosition.longitude) &&
      !movedOver1Km(savedPosition.latitude, savedPosition.longitude, latitude, longitude)) return;

  #if HAS_WIFI
  // 2 decimals, about 1 km, since the web page shows it on the home network. That is
  // at most 0.8 km off, so the next fix at the same place does not save it again.
  latitude = roundedPosition(latitude);
  longitude = roundedPosition(longitude);
  #endif
  savedPosition = { latitude, longitude };
  writePosition(savedPosition);
  sunDay = NO_DAY;  // the sun times change with the place
  debugLine(F("POSITION SAVED"));
}

const SunTimes* todaysSun() {
  if (!validPosition(savedPosition.latitude, savedPosition.longitude)) return nullptr;
  uint16_t today = localSecondsNow() / 86400UL;
  if (today != sunDay) {
    #if HAS_WIFI
    // The offset at noon, so a daylight saving change in the night does not move the day's times
    long offset = zoneOffsetSeconds(utcFromLocal(today * 86400UL + 43200UL));
    #else
    long offset = UTC_OFFSET_SECONDS;
    #endif
    sunToday = sunTimes(today, savedPosition.latitude, savedPosition.longitude, offset / 60);
    sunDay = today;
  }
  return &sunToday;
}

void forgetSunTimes() {
  sunDay = NO_DAY;
}


#endif
