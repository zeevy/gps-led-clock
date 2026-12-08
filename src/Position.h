/**
 * @file Position.h
 * @brief The saved GPS position and today's sunrise and sunset
 *
 * @license MIT
 */

#ifndef POSITION_H
#define POSITION_H

#include <Sun.h>

#include "ClockSetup.h"

#if USE_SUN
/** @brief Reads the saved position */
void loadPosition();

/** @brief Saves the GPS position the first time the GPS has a fix, and again when it moves more than 1 km */
void updatePosition();

/** @brief Today's sunrise and sunset, worked out once a day. nullptr until there is a position. */
const SunTimes* todaysSun();

/** @brief The sun times are worked out again, for example after a time zone change */
void forgetSunTimes();

#endif

#endif // POSITION_H
