/**
 * @file Gps.h
 * @brief The GPS module: its sentences, the time, the position and the satellites
 *
 * The NMEA parser and both satellite counters live in Gps.cpp only.
 *
 * @license MIT
 */

#ifndef GPS_H
#define GPS_H

#include "ClockSetup.h"

/**
 * @brief Feeds all waiting GPS characters to the parser.
 * At 9600 baud about 1 character arrives every millisecond. The Nano's software
 * serial buffer holds 63, so call this at least every 50 ms, also inside animations.
 */
void readGps();

/** @brief True if sentences with a good checksum arrived in the last GPS_NO_DATA_TIMEOUT_MS */
bool gpsSendingData();

/** @brief Satellites in view over all systems */
int countSatsInView();

/** @brief A new date and time from the GPS, in UTC seconds from 2000. False when none came. */
bool gpsTakeTime(uint32_t* utc2000);

#if USE_SUN
/** @brief A new position from the GPS. False when none came or it is not valid. */
bool gpsTakePosition(float* latitude, float* longitude);
#endif

// The counts for the serial log and the web UI
uint32_t gpsChars();
uint32_t gpsGoodSentences();
uint32_t gpsBadSentences();
uint32_t gpsSatsUsed();      // the satellites used for a position fix
bool gpsHasFix();            // a position fix in the last GPS_NO_DATA_TIMEOUT_MS

#endif // GPS_H
