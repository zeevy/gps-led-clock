/**
 * @file Firmware.h
 * @brief A new firmware from the web page, and its trial on the ESP32
 *
 * The web page sends the app file of a release (WebUi.cpp, POST /api/firmware). The
 * clock checks it as it comes in (lib/WifiLogic/FirmwareFile.h), writes it, and starts
 * from it.
 *
 * ESP32: the new firmware goes into the other app slot. The bootloader is built with
 * rollback on (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE), so the new firmware starts on
 * trial, and a restart before it is marked good starts the old one again. It is marked
 * good once it has been online on the home Wi-Fi for 10 seconds. A crash, a hang, or
 * no Wi-Fi for 10 minutes brings the old firmware back. A timer outside the loop
 * restarts a firmware that hangs. While on trial, power saving keeps the Wi-Fi on, the
 * restart button waits, and no other firmware is taken: it would go into the slot of
 * the old one.
 *
 * D1 mini: the ESP8266 writes the new firmware after the running one, and copies it
 * over at the next start. It has no rollback, so a firmware that does not start needs
 * the cable.
 *
 * @license MIT
 */

#ifndef FIRMWARE_H
#define FIRMWARE_H

#include "board.h"

#if HAS_WIFI

#include <WebJson.h>

/** @brief The firmware version: the release tag, the git commit, or "dev" */
const char* fwVersion();

/** @brief The first call in setup(): starts the trial timer of a new ESP32 firmware */
void fwBegin();

/**
 * @brief Runs the trial. Call it often.
 * @param online joined the home network
 */
void fwUpdate(uint32_t nowMs, bool online);

/** @brief A new ESP32 firmware is on trial */
bool fwOnTrial();

/** @brief The slot, the trial and the largest file, for GET /api/system */
void fwFillSystem(SystemView* view);

/**
 * @brief Starts an upload. The calls return 0 while it goes on, else the HTTP status
 * of the refusal, with the reason in fwError(). After a refusal the upload is over.
 * @param length the file length, 0 when it is not known (the D1 mini form)
 */
uint16_t fwStart(long length);

uint16_t fwWrite(const uint8_t* data, size_t length);

/** @brief The end of the file: the last checks. 0 means it starts at the next restart. */
uint16_t fwFinish();

/** @brief The upload broke off: nothing is kept */
void fwAbort();

const char* fwError();

#endif

#endif  // FIRMWARE_H
