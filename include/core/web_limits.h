/**
 * @file web_limits.h
 * @brief The largest POST body the web server reads (tested on the PC)
 *
 * Both web servers read a whole form body into the heap before any handler runs, sized
 * by the Content-Length the client sends. tools/patch_webserver.py patches both
 * libraries to answer 413 first for a body over WEB_MAX_POST_BODY_BYTES. The patched
 * library includes this file as "core/web_limits.h", and platformio.ini adds -I include.
 *
 * The ESP32 patch is the same text as in the owner's tef668x project, because both
 * projects build against the same shared PlatformIO package. tef668x has its own file
 * with this name and its own limit.
 *
 * @license MIT
 */

#ifndef CORE_WEB_LIMITS_H
#define CORE_WEB_LIMITS_H

#include <stdbool.h>
#include <stdint.h>

/*
 * The longest forms the page sends are the settings form with every field (about 400
 * bytes, and up to 3 times that when every character of the zone rule and the welcome
 * text is sent as %XX) and a list of 8 reminders (up to about 1.2 KB the same way).
 * 2048 leaves room and keeps the D1 mini heap safe.
 */
#define WEB_MAX_POST_BODY_BYTES 2048u

/*
 * The server gives the header value as a signed number from String::toInt(): 0 for
 * text it cannot read, below 0 for a value with a minus sign. Below 0 is refused.
 */
static inline bool webPostBodyTooLarge(long contentLength, uint32_t capBytes) {
  return contentLength < 0 || (uint32_t)contentLength > capBytes;
}

#endif /* CORE_WEB_LIMITS_H */
