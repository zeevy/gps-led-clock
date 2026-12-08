/**
 * @file WebSocketText.h
 * @brief The parts of a WebSocket (RFC 6455) that need no network, for the live LED view
 * on the ESP32 boards (tested on the PC)
 *
 * The clock only sends: the state as text, twice a second. The one frame from the page
 * that matters is a close; anything else is read and dropped.
 *
 * The accept key is the base 64 of the SHA-1 of the page's key with a fixed GUID after
 * it. The SHA-1 itself is the caller's: the ESP32 has it in mbedTLS.
 *
 * Taken from the owner's tef668x project (MIT).
 *
 * @license MIT
 */

#ifndef WEB_SOCKET_TEXT_H
#define WEB_SOCKET_TEXT_H

#include <stddef.h>
#include <stdint.h>

const size_t WS_KEY_LENGTH = 24;     // the page's key: 16 random bytes in base 64, 2 of them padding
#define WS_GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
const size_t WS_HASH_INPUT_LENGTH = WS_KEY_LENGTH + sizeof(WS_GUID) - 1;
const size_t WS_DIGEST_LENGTH = 20;  // a SHA-1 digest
const size_t WS_ACCEPT_LENGTH = 28;  // its base 64
const size_t WS_HEADER_MAX = 4;      // 2 bytes up to 125 bytes of text, 4 up to 65535
const size_t WS_TEXT_MAX = 65535;

/**
 * @brief The text to hash: the page's key with the GUID after it
 * @return false for a key that is not 22 base 64 characters and 2 padding characters,
 * or when out cannot hold the text and its end mark
 */
bool wsHashInput(const char* key, char* out, size_t size);

/** @brief The accept key for the SHA-1 of that text. out needs WS_ACCEPT_LENGTH + 1 bytes. */
void wsAcceptKey(const uint8_t digest[WS_DIGEST_LENGTH], char* out);

/** @brief The header of one whole text frame of length bytes: its length, 2 or 4, or 0 when too long */
size_t wsTextHeader(size_t length, uint8_t out[WS_HEADER_MAX]);

/** @brief true when bytes from the page start a close frame */
bool wsIsClose(const uint8_t* data, size_t length);

#endif // WEB_SOCKET_TEXT_H
