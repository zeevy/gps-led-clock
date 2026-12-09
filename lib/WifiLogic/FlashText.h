/**
 * @file FlashText.h
 * @brief FlashText, a fixed text made with F("..."), for the replies, JSON keys and
 * error texts of the Wi-Fi boards (tested on the PC)
 *
 * The D1 mini keeps every constant text in RAM unless it is in flash, and it can read
 * its flash only in whole 4 byte words. A plain string call such as strcmp() or a "%s"
 * on a flash text crashes it. FlashText is its own type, so the compiler refuses such
 * a call: a FlashText goes only to the helpers below, to JsonOut and to the _P calls
 * and F() overloads of the core.
 *
 * The ESP32 reads its flash like RAM, and the PC has no flash. There F() gives a plain
 * text behind the same type, so the tests check the same code.
 *
 * @license MIT
 */

#ifndef FLASH_TEXT_H
#define FLASH_TEXT_H

#include <stddef.h>
#include <stdio.h>

#if defined(ARDUINO)
#include <WString.h>  // F() and __FlashStringHelper
#include <pgmspace.h>  // PSTR() and snprintf_P()
#else
class __FlashStringHelper;
#define F(text) (reinterpret_cast<const __FlashStringHelper*>(text))
#define PSTR(text) (text)
#define snprintf_P snprintf
#endif

/** @brief A fixed text from F("..."): in flash on the D1 mini */
typedef const __FlashStringHelper* FlashText;

/** @brief The address of a fixed text, for the _P calls of the core */
inline const char* flashAddress(FlashText text) { return reinterpret_cast<const char*>(text); }

/** @brief true when text, which is in RAM, is the same as fixed */
bool sameText(const char* text, FlashText fixed);

/** @brief Copies a fixed text into out, cut to size - 1 characters, always ended */
void copyText(char* out, size_t size, FlashText text);

/**
 * @brief snprintf() with the format kept in flash. The format must be a text in quotes,
 * and the %s values must be in RAM.
 */
#define formatText(out, size, format, ...) snprintf_P((out), (size), PSTR(format), ##__VA_ARGS__)

#endif // FLASH_TEXT_H
