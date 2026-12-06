/**
 * @file FlashTables.h
 * @brief Keeps constant tables in flash on AVR (only for the .cpp files of this library)
 *
 * The Nano has only 2 KB of RAM, so text and tables stay in flash there and are
 * copied out with copyFromFlash(). Other boards and the PC read them like normal
 * arrays.
 *
 * @license MIT
 */

#ifndef FLASH_TABLES_H
#define FLASH_TABLES_H

#include <string.h>

#if defined(__AVR__)
#include <avr/pgmspace.h>
#define IN_FLASH PROGMEM
#define copyFromFlash memcpy_P
#else
#define IN_FLASH
#define copyFromFlash memcpy
#endif

#endif // FLASH_TABLES_H
