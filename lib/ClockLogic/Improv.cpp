/**
 * @file Improv.cpp
 * @brief Improv Wi-Fi frames on the serial port
 * @license MIT
 */

#include "Improv.h"

#include <string.h>

static const char HEADER[] = "IMPROV";
static const uint8_t VERSION = 1;

ImprovFeed ImprovReader::start(uint8_t byte) {
  if (byte != HEADER[0]) return IMPROV_NOT_MINE;
  frame_[0] = byte;
  sum_ = byte;
  at_ = 1;
  return IMPROV_TAKEN;
}

ImprovFeed ImprovReader::feed(uint8_t byte, uint32_t nowMs) {
  if (at_ > 0 && nowMs - lastMs_ >= IMPROV_BYTE_GAP_MS) at_ = 0;  // the rest never came
  lastMs_ = nowMs;
  if (at_ == 0) return start(byte);

  bool fits = true;
  if (at_ < 6) fits = byte == (uint8_t)HEADER[at_];
  else if (at_ == 6) fits = byte == VERSION;
  else if (at_ == 8) fits = byte <= IMPROV_DATA_MAX;
  if (!fits) {
    at_ = 0;
    return start(byte);  // the byte may start the next frame
  }

  if (at_ >= 9 && at_ == 9 + frame_[8]) {  // the checksum ends the frame
    at_ = 0;
    return byte == sum_ ? IMPROV_FRAME : IMPROV_BAD_SUM;
  }
  frame_[at_++] = byte;
  sum_ += byte;
  return IMPROV_TAKEN;
}

// Copies a text that has its length first, and moves *at past it.
// false when it runs past the data, does not fit in size, or has a 0 byte.
static bool takeText(const uint8_t* data, uint8_t length, uint8_t* at, char* out, size_t size) {
  if (*at >= length) return false;
  uint8_t textLength = data[(*at)++];
  if (textLength >= size || textLength > length - *at) return false;
  if (memchr(data + *at, 0, textLength) != nullptr) return false;
  memcpy(out, data + *at, textLength);
  out[textLength] = '\0';
  *at += textLength;
  return true;
}

bool improvParseCommand(const uint8_t* data, uint8_t length, ImprovCommand* command) {
  if (length < 2 || data[1] != length - 2) return false;
  command->id = data[0];
  command->ssid[0] = '\0';
  command->password[0] = '\0';
  if (command->id != IMPROV_WIFI_SETTINGS) return true;

  uint8_t at = 2;
  return takeText(data, length, &at, command->ssid, sizeof(command->ssid)) && command->ssid[0] != '\0' &&
         takeText(data, length, &at, command->password, sizeof(command->password)) && at == length;
}

size_t improvFrame(uint8_t* out, size_t size, uint8_t type, const uint8_t* data, uint8_t length) {
  size_t total = 11 + (size_t)length;  // header 6, version, type, length, data, checksum, line end
  if (total > size) return 0;
  memcpy(out, HEADER, 6);
  out[6] = VERSION;
  out[7] = type;
  out[8] = length;
  if (length > 0) memcpy(out + 9, data, length);
  uint8_t sum = 0;
  for (size_t i = 0; i < 9 + (size_t)length; i++) sum += out[i];
  out[9 + length] = sum;
  out[10 + length] = '\n';
  return total;
}

size_t improvResult(uint8_t* out, size_t size, uint8_t command, const char* const* texts, uint8_t count) {
  size_t total = 2;
  for (uint8_t i = 0; i < count; i++) total += 1 + strlen(texts[i]);
  if (total > size || total > 255) return 0;
  out[0] = command;
  out[1] = (uint8_t)(total - 2);
  size_t at = 2;
  for (uint8_t i = 0; i < count; i++) {
    size_t textLength = strlen(texts[i]);
    out[at++] = (uint8_t)textLength;
    memcpy(out + at, texts[i], textLength);
    at += textLength;
  }
  return total;
}

void ImprovJoinWatch::start(uint32_t nowMs) {
  startMs_ = nowMs;
  used_ = false;
}

ImprovJoin ImprovJoinWatch::update(uint32_t nowMs, bool pending, bool online) {
  if (nowMs - startMs_ >= IMPROV_JOIN_LIMIT_MS) return IMPROV_JOIN_FAILED;
  if (pending) {
    used_ = false;
    return IMPROV_JOIN_WAIT;
  }
  if (!used_) {
    used_ = true;
    usedMs_ = nowMs;
  }
  return online && nowMs - usedMs_ >= IMPROV_SETTLE_MS ? IMPROV_JOIN_DONE : IMPROV_JOIN_WAIT;
}
