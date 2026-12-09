/**
 * @file WebOrigin.cpp
 * @brief The Host and Origin checks (see WebOrigin.h)
 *
 * @license MIT
 */

#include "WebOrigin.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>

/** The length of host without a ":port" at the end, or 0 when the port is not digits */
static size_t withoutPort(const char* host) {
  const char* colon = strrchr(host, ':');
  if (colon == nullptr || (host[0] == '[' && strchr(colon, ']') != nullptr)) return strlen(host);
  if (colon[1] == '\0') return 0;
  for (const char* p = colon + 1; *p; p++) {
    if (*p < '0' || *p > '9') return 0;
  }
  return (size_t)(colon - host);
}

/** Four numbers of 0 to 255 split by dots */
static bool isIpv4(const char* text, size_t length) {
  uint8_t parts = 0;
  size_t i = 0;
  while (i < length) {
    unsigned value = 0;
    size_t digits = 0;
    while (i < length && text[i] >= '0' && text[i] <= '9' && digits < 4) {
      value = value * 10 + (unsigned)(text[i] - '0');
      i++;
      digits++;
    }
    if (digits == 0 || digits > 3 || value > 255) return false;
    parts++;
    if (i == length) break;
    if (text[i] != '.' || parts == 4) return false;
    i++;
    if (i == length) return false;  // a dot at the end
  }
  return parts == 4;
}

/** Hex digits and colons in [ ], with an optional %zone, as a browser writes an IPv6 Host */
static bool isIpv6(const char* text, size_t length) {
  if (length < 4 || text[0] != '[' || text[length - 1] != ']') return false;
  bool colon = false;
  for (size_t i = 1; i < length - 1; i++) {
    char c = text[i];
    if (c == ':') colon = true;
    else if (c == '%') return colon;  // the zone after the address
    else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') || c == '.')) return false;
  }
  return colon;
}

bool webHostAllowed(const char* host, const char* ownName) {
  if (host == nullptr || ownName == nullptr || ownName[0] == '\0') return false;
  size_t length = withoutPort(host);
  if (length == 0) return false;
  if (isIpv4(host, length) || isIpv6(host, length)) return true;
  size_t nameLength = strlen(ownName);
  if (length < nameLength || strncasecmp(host, ownName, nameLength) != 0) return false;
  if (length == nameLength) return true;
  // A domain after the name: a dot, then letters, digits, dashes and dots, not ending in a dot
  if (host[nameLength] != '.' || length == nameLength + 1 || host[length - 1] == '.') return false;
  for (size_t i = nameLength + 1; i < length; i++) {
    char c = host[i];
    bool fits = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.';
    if (!fits) return false;
  }
  return true;
}

bool webOriginAllowed(const char* origin, const char* host) {
  if (origin == nullptr || origin[0] == '\0') return true;
  if (host == nullptr || strncmp(origin, "http://", 7) != 0) return false;
  return strcasecmp(origin + 7, host) == 0;
}
