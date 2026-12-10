/**
 * @file TimeZone.h
 * @brief Local time from a time zone rule with daylight saving, on the Wi-Fi boards
 * (tested on the PC)
 *
 * The rule is a POSIX TZ string, for example "IST-5:30" for India or
 * "AEST-10AEDT,M10.1.0,M4.1.0/3" for Sydney. The C library works it out, so the
 * firmware carries no zone database. The Nano has no such library and uses the fixed
 * offset in config.h.
 *
 * @license MIT
 */

#ifndef TIME_ZONE_H
#define TIME_ZONE_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Sets the zone rule. An empty or broken rule counts as UTC. The C library
 * cannot read a negative change hour (Greenland changes at "/-1", 23:00 the day before),
 * and would keep summer time all year. Such an hour is read as 00:00, so the change
 * comes that many hours late instead.
 */
void setZoneRule(const char* rule);

/**
 * @brief The rule with each negative change hour as 0, as setZoneRule() gives it to the
 * C library. The NTP setup sets the rule again, so it uses this too. out may be rule.
 */
void zoneRuleForLibrary(const char* rule, char* out, size_t size);

/**
 * @brief Local time minus UTC, in seconds, at a moment
 * @param utcSeconds UTC seconds from 2000-01-01
 */
int32_t zoneOffsetSeconds(uint32_t utcSeconds);

/**
 * @brief UTC from a local time, for the serial test commands and the sun times
 *
 * Every local time that exists comes back from the UTC it gives. In the hour a
 * daylight saving switch skips, the answer is an hour off, either way. In the hour
 * that comes twice, it is one of the two.
 * @param localSeconds local seconds from 2000-01-01
 */
uint32_t utcFromLocalSeconds(uint32_t localSeconds);

#endif // TIME_ZONE_H
