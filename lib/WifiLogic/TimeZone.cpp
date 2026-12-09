/**
 * @file TimeZone.cpp
 * @brief Local time from a time zone rule (see TimeZone.h)
 *
 * @license MIT
 */

#include "TimeZone.h"

#include <stdlib.h>
#include <time.h>

#include "ClockLogic.h"
#include "Settings.h"

void zoneRuleForLibrary(const char* rule, char* out, size_t size) {
  if (size == 0) return;
  size_t o = 0;
  for (const char* p = rule; *p && o + 1 < size; p++) {
    out[o++] = *p;
    if (*p == '/' && p[1] == '-') {  // "/-1" or "/-1:30" becomes "/0"
      if (o + 1 < size) out[o++] = '0';
      p++;
      while (p[1] == ':' || (p[1] >= '0' && p[1] <= '9')) p++;
    }
  }
  out[o] = '\0';
}

void setZoneRule(const char* rule) {
  char forLibrary[ZONE_RULE_SIZE];
  zoneRuleForLibrary(rule, forLibrary, sizeof(forLibrary));
  setenv("TZ", forLibrary, 1);  // setenv keeps its own copy
  tzset();
}

int32_t zoneOffsetSeconds(uint32_t utcSeconds) {
  time_t moment = (time_t)((int64_t)utcSeconds + SECONDS_1970_TO_2000);  // 64 bits: 2106 and later do not wrap
  struct tm local;
  if (localtime_r(&moment, &local) == nullptr) return 0;
  // West of UTC the first hours of 2000 are still 1999 in local time, before
  // secondsSince2000() starts. No zone changes its clock on 1 January, so the
  // offset a day later is the same.
  if (local.tm_year < 100) return zoneOffsetSeconds(utcSeconds + 86400UL);
  uint32_t localSeconds = secondsSince2000(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                                           local.tm_hour, local.tm_min, local.tm_sec);
  return (int32_t)(localSeconds - utcSeconds);
}

uint32_t utcFromLocalSeconds(uint32_t localSeconds) {
  // The offset at about that moment, then again at the moment it gives
  return localSeconds - zoneOffsetSeconds(localSeconds - zoneOffsetSeconds(localSeconds));
}
