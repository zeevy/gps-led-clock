/**
 * @file board_info.h
 * @brief The chip facts the System screen shows: chip, flash, memory, firmware size,
 * temperature, MAC and why the chip last started. Wi-Fi boards only.
 *
 * @license MIT
 */

#ifndef BOARD_INFO_H
#define BOARD_INFO_H

#include "board.h"

#if HAS_WIFI

#include <WebJson.h>

/** @brief Fills the chip part of GET /api/system */
void boardFillSystem(SystemView* view);

#endif

#endif // BOARD_INFO_H
