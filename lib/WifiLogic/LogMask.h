/**
 * @file LogMask.h
 * @brief The scroll texts that carry the web PIN or the hotspot password, and the mask
 * that hides those digits in the serial log (tested on the PC)
 *
 * The digits after the word PIN or PASSWORD print as stars, so a log pasted into an
 * issue does not give them away. The word counts at the start of the text or after a
 * space. The texts below are the only ones that carry a secret. src formats them with
 * PSTR(), and the tests check that the mask hides the secret in each one.
 *
 * @license MIT
 */

#ifndef LOG_MASK_H
#define LOG_MASK_H

#include <stddef.h>

#define SECRET_TEXT_HOTSPOT "WIFI SETUP %s PASSWORD %s"  // hotspot name, hotspot password
#define SECRET_TEXT_PIN " PIN %s"                        // after "WIFI OK <address>"
#define SECRET_TEXT_STATUS "%s.local %s PIN %s"          // host name, address, PIN
#define SECRET_TEXT_START_PIN "WEB PIN %s"                // once after each start

/**
 * @brief Gives out the text in pieces, in order
 * @param out gets each piece. hide is true for the digits of a secret: print one '*'
 * for each of its bytes.
 */
void maskSecrets(const char* text, void (*out)(const char* piece, size_t length, bool hide));

#endif // LOG_MASK_H
