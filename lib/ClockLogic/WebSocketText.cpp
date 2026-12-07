/**
 * @file WebSocketText.cpp
 * @brief The WebSocket parts that need no network (see WebSocketText.h)
 *
 * @license MIT
 */

#include "WebSocketText.h"

#include <string.h>

static const char BASE64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static bool isBase64(char c) {
  return c != '\0' && strchr(BASE64, c) != nullptr;
}

bool wsHashInput(const char* key, char* out, size_t size) {
  if (key == nullptr || size < WS_HASH_INPUT_LENGTH + 1 || strlen(key) != WS_KEY_LENGTH) return false;
  for (size_t i = 0; i < WS_KEY_LENGTH - 2; i++) {
    if (!isBase64(key[i])) return false;
  }
  if (key[WS_KEY_LENGTH - 2] != '=' || key[WS_KEY_LENGTH - 1] != '=') return false;
  memcpy(out, key, WS_KEY_LENGTH);
  memcpy(out + WS_KEY_LENGTH, WS_GUID, sizeof(WS_GUID));  // with its end mark
  return true;
}

void wsAcceptKey(const uint8_t digest[WS_DIGEST_LENGTH], char* out) {
  size_t o = 0;
  // Six whole groups of 3 bytes, then the last 2 bytes with one pad character
  for (size_t i = 0; i < WS_DIGEST_LENGTH; i += 3) {
    bool third = i + 2 < WS_DIGEST_LENGTH;
    uint32_t bits = ((uint32_t)digest[i] << 16) | ((uint32_t)digest[i + 1] << 8) | (third ? digest[i + 2] : 0);
    out[o++] = BASE64[(bits >> 18) & 63];
    out[o++] = BASE64[(bits >> 12) & 63];
    out[o++] = BASE64[(bits >> 6) & 63];
    out[o++] = third ? BASE64[bits & 63] : '=';
  }
  out[o] = '\0';
}

size_t wsTextHeader(size_t length, uint8_t out[WS_HEADER_MAX]) {
  out[0] = 0x81;  // the last frame of the message, text. A server never masks.
  if (length <= 125) {
    out[1] = (uint8_t)length;
    return 2;
  }
  if (length <= WS_TEXT_MAX) {
    out[1] = 126;
    out[2] = (uint8_t)(length >> 8);
    out[3] = (uint8_t)length;
    return 4;
  }
  return 0;
}

bool wsIsClose(const uint8_t* data, size_t length) {
  return data != nullptr && length > 0 && (data[0] & 0x0F) == 0x8;
}
