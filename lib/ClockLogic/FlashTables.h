/**
 * @file FlashTables.h
 * @brief Keeps constant tables in flash on AVR, read back with copyFromFlash(), readFlashByte() or readFlashWord()
 *
 * FLASH_TEXT("SNOOZE ") keeps a text in flash in the middle of the code, for
 * TextWriter::addFlash().
 *
 * The Nano has only 2 KB of RAM, so text and tables stay in flash there and are
 * copied out with copyFromFlash(). Other boards and the PC read them like normal
 * arrays.
 *
 * @license MIT
 */

#ifndef FLASH_TABLES_H
#define FLASH_TABLES_H

#include <stdint.h>
#include <string.h>

#if defined(__AVR__)
#include <avr/pgmspace.h>
#define IN_FLASH PROGMEM
#define copyFromFlash memcpy_P
#define readFlashByte(address) pgm_read_byte(address)
#define readFlashWord(address) pgm_read_word(address)
#define FLASH_TEXT(text) PSTR(text)
#else
#define IN_FLASH
#define copyFromFlash memcpy
#define readFlashByte(address) (*(const uint8_t*)(address))
#define readFlashWord(address) (*(const uint16_t*)(address))
#define FLASH_TEXT(text) (text)
#endif

#endif // FLASH_TABLES_H
