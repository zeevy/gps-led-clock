/**
 * @file Gps.cpp
 * @brief The GPS module: its sentences, the time, the position and the satellites
 * @license MIT
 */

#include "Gps.h"

#include <Arduino.h>
#include <TinyGPS++.h>
#include <ClockLogic.h>

static TinyGPSPlus gps;  // Parses the NMEA sentences from the GPS

// Satellites in view: field 3 of the GSV sentence of each satellite system.
// The NEO-6M sends GPGSV. Many clones also send BeiDou (BDGSV). For a GLONASS
// module add "GLGSV" here and in countSatsInView().
static TinyGPSCustom satsInViewGps(gps, "GPGSV", 3);
static TinyGPSCustom satsInViewBeidou(gps, "BDGSV", 3);

static unsigned long lastGoodSentenceMs = 0;  // When the last GPS sentence with a good checksum arrived

void readGps() {
  while (gpsSerial().available()) {
    // encode() returns true when a sentence ends with a good checksum
    if (gps.encode(gpsSerial().read())) {
      lastGoodSentenceMs = millis();
    }
  }
}

/** Noise or a wrong baud rate gives bad checksums, so that counts as no data. */
bool gpsSendingData() {
  return gps.passedChecksum() > 0 && millis() - lastGoodSentenceMs < GPS_NO_DATA_TIMEOUT_MS;
}

/**
 * Each system sends its own GSV sentence. Counts older than SATS_IN_VIEW_MAX_AGE_MS are
 * skipped, for example a system the GPS stopped reporting.
 */
int countSatsInView() {
  TinyGPSCustom* systems[] = { &satsInViewGps, &satsInViewBeidou };
  int total = 0;
  for (TinyGPSCustom* system : systems) {
    if (system->isValid() && system->age() < SATS_IN_VIEW_MAX_AGE_MS) {
      total += atoi(system->value());
    }
  }
  return total;
}

/**
 * Comes each time an RMC sentence brings a new date and time.
 *
 * Indoors the GPS often sees satellites but has no position fix. It still sends the
 * time, from a satellite it can decode or from its backup clock. So no fix is needed.
 * Without any time the GPS sends empty fields, which read as the year 2000, so the
 * year check filters that out.
 */
bool gpsTakeTime(uint32_t* utc2000) {
  if (!gps.date.isUpdated()) return false;
  uint16_t year = gps.date.year();  // reading it clears isUpdated()
  if (!gps.date.isValid() || !gps.time.isValid() || year < MIN_VALID_GPS_YEAR) return false;
  *utc2000 = secondsSince2000(year, gps.date.month(), gps.date.day(),
                              gps.time.hour(), gps.time.minute(), gps.time.second());
  return true;
}

#if USE_SUN
bool gpsTakePosition(float* latitude, float* longitude) {
  if (!gps.location.isUpdated()) return false;
  *latitude = gps.location.lat();  // reading it clears isUpdated()
  *longitude = gps.location.lng();
  return gps.location.isValid();
}
#endif

uint32_t gpsChars() {
  return gps.charsProcessed();
}

uint32_t gpsGoodSentences() {
  return gps.passedChecksum();
}

uint32_t gpsBadSentences() {
  return gps.failedChecksum();
}

uint32_t gpsSatsUsed() {
  return gps.satellites.isValid() ? gps.satellites.value() : 0;
}

bool gpsHasFix() {
  return gps.location.isValid() && gps.location.age() < GPS_NO_DATA_TIMEOUT_MS;
}
