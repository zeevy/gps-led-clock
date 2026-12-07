/**
 * @file web_read.h
 * @brief Reads with limits for the D1 mini web server (ESP8266WebServer of core 3.1.2)
 *
 * The core reads the request line, each header and each line of a form with
 * readStringUntil(). That has no length limit and waits again after each byte, so a
 * long line could use up the heap, and a client that sends one byte a second could
 * hold the clock as long as it likes. A form field that never ends holds it for good.
 * tools/patch_webserver.py makes the core's Parsing-impl.h read with these instead:
 * - a line over WEB_MAX_LINE_BYTES ends the request with 431,
 * - the whole request must come within WEB_MAX_REQUEST_MS, or it ends with 408. A
 *   signed in firmware upload gets WEB_MAX_UPLOAD_MS (webRequestAllowUpload()).
 * - a form field that is not a file is at most WEB_MAX_FIELD_BYTES, and a multipart
 *   form has at most WEB_MAX_FORM_FIELDS of them, or it ends with 413. The core does
 *   not check that count before it writes the next field, and its name can be a whole
 *   line long. The only multipart form is the firmware upload, with just the file.
 * - a url encoded body or a query string has at most WEB_MAX_ARGS fields, or it ends
 *   with 413. The core makes one block of 24 bytes a field, so a 2 KB body of "a&a&..."
 *   asked for 24 KB at once.
 * A request that broke a limit is closed, and no handler runs for it.
 *
 * The core's Parsing-impl.h is a template header, compiled into each file that
 * includes ESP8266WebServer.h, so the request's state is in inline variables: one copy
 * for the whole firmware.
 *
 * @license MIT
 */

#ifndef CORE_WEB_READ_H
#define CORE_WEB_READ_H

#include <Arduino.h>

#include "core/web_limits.h"

inline uint32_t webRequestStartMs = 0;
inline uint32_t webRequestBudgetMs = WEB_MAX_REQUEST_MS;
inline bool webRequestBroken = false;

/** @brief A new request starts */
inline void webRequestBegin() {
  webRequestStartMs = millis();
  webRequestBudgetMs = WEB_MAX_REQUEST_MS;
  webRequestBroken = false;
}

/** @brief The firmware upload of a signed in browser: it gets more time */
inline void webRequestAllowUpload() {
  webRequestBudgetMs = WEB_MAX_UPLOAD_MS;
}

inline bool webRequestLate() {
  return millis() - webRequestStartMs >= webRequestBudgetMs;
}

/** @brief Ends the request: a short answer, then the connection closes */
template <typename Client>
void webRequestFail(Client& client, const __FlashStringHelper* status) {
  if (webRequestBroken) return;
  webRequestBroken = true;
  client.print(F("HTTP/1.1 "));
  client.print(status);
  client.print(F("\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
  client.stop();
}

/** @brief readStringUntil() with the line and time limits. Empty once the request failed. */
template <typename Client>
String webReadLine(Client& client, char end) {
  String line;
  uint32_t lastMs = millis();
  while (!webRequestBroken) {
    if (webRequestLate()) {
      webRequestFail(client, F("408 Request Timeout"));
      break;
    }
    int c = client.read();
    if (c < 0) {
      // As readStringUntil(): the line ends when the client closes or waits too long
      if (!client.connected() || millis() - lastMs >= client.getTimeout()) return line;
      yield();
      continue;
    }
    lastMs = millis();
    if (c == end) return line;
    if (line.length() >= WEB_MAX_LINE_BYTES) {
      webRequestFail(client, F("431 Request Header Fields Too Large"));
      break;
    }
    line += (char)c;
  }
  return String();
}

/** @brief A plain body, with the time limit. Waits up to HTTP_MAX_POST_WAIT for each next byte. */
template <typename Client>
bool webReadBody(Client& client, size_t length, String& body) {
  if (length > 0 && !body.reserve(length)) return false;
  uint32_t lastMs = millis();
  while (body.length() < length) {
    if (webRequestBroken) return false;
    if (webRequestLate()) {
      webRequestFail(client, F("408 Request Timeout"));
      return false;
    }
    int c = client.read();
    if (c < 0) {
      if (!client.connected() || millis() - lastMs >= HTTP_MAX_POST_WAIT) return false;
      yield();
      continue;
    }
    lastMs = millis();
    body += (char)c;
  }
  return true;
}

#endif /* CORE_WEB_READ_H */
