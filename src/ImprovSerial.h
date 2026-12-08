/**
 * @file ImprovSerial.h
 * @brief Improv Wi-Fi on the USB serial port, for the install page, on the ESP32 boards
 * and the D1 mini
 *
 * The frames and the wait for the join are in lib/ClockLogic/Improv.h, with PC tests.
 * This file answers the page: the state, the firmware name and version, the networks
 * around, and a new network to join.
 *
 * A new network is first tried with the old one kept in a copy, and saved only when the
 * clock joins. After 18 s without a join, the page hears "unable to connect" and the
 * clock goes back to the old network. The password is never written to the log.
 *
 * @license MIT
 */

#ifndef IMPROV_SERIAL_H
#define IMPROV_SERIAL_H

#include "board.h"

#if HAS_WIFI

#include <Settings.h>

/** @brief Call once in setup(), after netBegin() */
void improvBegin(const Settings* settings);

/**
 * @brief Takes one byte from the serial port
 * @return false when the byte is not part of an Improv frame: it goes to the test commands
 */
bool improvTakeByte(uint8_t byte, uint32_t nowMs);

/** @brief Sends the networks once the scan is done, and the result of a join. Call it often. */
void improvUpdate(uint32_t nowMs);

#endif

#endif // IMPROV_SERIAL_H
