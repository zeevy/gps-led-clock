/**
 * @file web_limits.h
 * @brief The largest POST body the web server reads, and how long it may take (tested on the PC)
 *
 * Both web servers read a whole form body into the heap before any handler runs, sized
 * by the Content-Length the client sends. tools/patch_webserver.py patches both
 * libraries to answer 413 first for a body over WEB_MAX_POST_BODY_BYTES. The patched
 * library includes this file as "core/web_limits.h", and platformio.ini adds -I include.
 *
 * The first part of the ESP32 patch is the same text as in the owner's tef668x project,
 * because both projects build against the same shared PlatformIO package. tef668x has
 * its own file with this name and its own limit. The second part acts only when this
 * file defines WEB_REFUSE_MULTIPART and WEB_MAX_BODY_READ_MS, as this clock's does.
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
 * For this clock only. tef668x does not define these, so its builds work as before.
 * The second part of the shared ESP32 patch checks for them:
 * - WEB_REFUSE_MULTIPART: every multipart body is refused with 415 before it is read.
 *   The core reads each field of one into the heap, and waits again for each line, so a
 *   large or slow multipart POST could use up the heap or hold the display, on any
 *   route. No route of this clock needs one: the firmware upload is a plain body.
 * - WEB_MAX_BODY_READ_MS: a plain or url encoded body must come within this time. The
 *   core waits up to 5 s for each next piece, so a client that sends one byte at a time
 *   could hold the clock for hours.
 */
#define WEB_REFUSE_MULTIPART 1
#define WEB_MAX_BODY_READ_MS 5000u

/* The firmware upload: the whole file must come within this time */
#define WEB_MAX_UPLOAD_MS 120000u

/* The D1 mini server (core/web_read.h) */
#define WEB_MAX_LINE_BYTES 1024u   /* the request line, a header, or a line of a form */
#define WEB_MAX_FIELD_BYTES 256u   /* a form field that is not a file */
#define WEB_MAX_FORM_FIELDS 4u     /* fields that are not files, in a multipart form */
#define WEB_MAX_ARGS 32u           /* fields of a url encoded body or a query string */
#define WEB_MAX_REQUEST_MS 8000u   /* the whole request, but for a signed in firmware upload */

/*
 * The server gives the header value as a signed number from String::toInt(): 0 for
 * text it cannot read, below 0 for a value with a minus sign. Below 0 is refused.
 */
static inline bool webPostBodyTooLarge(long contentLength, uint32_t capBytes) {
  return contentLength < 0 || (uint32_t)contentLength > capBytes;
}

#endif /* CORE_WEB_LIMITS_H */
