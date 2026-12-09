/**
 * @file FirmwareFile.cpp
 * @brief The firmware file check and the trial timer (see FirmwareFile.h)
 *
 * @license MIT
 */

#include "FirmwareFile.h"

#include <string.h>

static const uint8_t IMAGE_MAGIC = 0xE9;
// esp_app_desc_t starts with 0xABCD5432, after the 24 byte image header and the 8 byte
// header of the first segment
static const uint8_t APP_DESC_AT = 32;
static const uint8_t APP_DESC_MAGIC[] = { 0x32, 0x54, 0xCD, 0xAB };

FlashText firmwareProblemText(FirmwareProblem problem) {
  switch (problem) {
    case FIRMWARE_NOT_FIRMWARE: return F("This is not a firmware file.");
    case FIRMWARE_FACTORY: return F("This is the factory file. Pick the file without .factory in its name.");
    case FIRMWARE_OTHER_BOARD: return F("This file is not firmware for this clock's board.");
    case FIRMWARE_TOO_SHORT: return F("The file ended too soon.");
    default: return F("");
  }
}

size_t firmwareTagBoardPart(const char* tag, char* out, size_t size) {
  const size_t start = sizeof(FIRMWARE_TAG_START) - 1;
  if (strncmp(tag, FIRMWARE_TAG_START, start) != 0) return 0;
  const char* colon = strchr(tag + start, ':');
  if (colon == nullptr || colon == tag + start) return 0;
  size_t length = (size_t)(colon - tag) + 1;
  if (length + 1 > size) return 0;
  memcpy(out, tag, length);
  out[length] = '\0';
  return length;
}

void FirmwareCheck::begin(const char* want, bool esp32) {
  size_t length = strlen(want);
  if (length >= FIRMWARE_TAG_MAX) length = 0;  // never found, so the file is refused
  memcpy(want_, want, length);
  wantLength_ = (uint8_t)length;
  // The search table (Knuth-Morris-Pratt): after a mismatch the search goes on from the
  // longest start of want that the bytes matched so far end with, so no tag is missed
  // when it starts inside a near match
  if (length > 0) back_[0] = 0;
  uint8_t k = 0;
  for (uint8_t i = 1; i < wantLength_; i++) {
    while (k > 0 && want_[i] != want_[k]) k = back_[k - 1];
    if (want_[i] == want_[k]) k++;
    back_[i] = k;
  }
  matched_ = 0;
  found_ = false;
  esp32_ = esp32;
  seen_ = 0;
}

void FirmwareCheck::feed(const uint8_t* data, size_t length) {
  for (size_t i = 0; i < length; i++) {
    char c = (char)data[i];
    if (seen_ < HEAD) head_[seen_] = data[i];
    seen_++;
    if (found_ || wantLength_ == 0) continue;
    while (matched_ > 0 && want_[matched_] != c) matched_ = back_[matched_ - 1];
    if (want_[matched_] == c) matched_++;
    if (matched_ == wantLength_) found_ = true;
  }
}

FirmwareProblem FirmwareCheck::early() const {
  // The factory file of the classic ESP32 and the S2 starts with 0x1000 bytes of 0xFF,
  // because their bootloader sits at 0x1000
  if (esp32_ && seen_ >= 1 && head_[0] == 0xFF) return FIRMWARE_FACTORY;
  if (seen_ >= 1 && head_[0] != IMAGE_MAGIC) return FIRMWARE_NOT_FIRMWARE;
  if (esp32_ && seen_ >= HEAD && memcmp(head_ + APP_DESC_AT, APP_DESC_MAGIC, sizeof(APP_DESC_MAGIC)) != 0) {
    return FIRMWARE_FACTORY;
  }
  return FIRMWARE_OK;
}

FirmwareProblem FirmwareCheck::result() const {
  FirmwareProblem problem = early();
  if (problem != FIRMWARE_OK) return problem;
  if (seen_ < (esp32_ ? HEAD : 1u)) return FIRMWARE_TOO_SHORT;
  return found_ ? FIRMWARE_OK : FIRMWARE_OTHER_BOARD;
}

bool firmwareFits(long length, uint32_t max) {
  return length > 0 && (unsigned long)length <= max;
}

void FirmwareTrial::begin(bool onTrial, uint32_t nowMs) {
  onTrial_ = onTrial;
  startMs_ = nowMs;
  online_ = false;
}

TrialStep FirmwareTrial::update(uint32_t nowMs, bool online) {
  if (!onTrial_) return TRIAL_NOTHING;
  if (online) {
    if (!online_) {
      online_ = true;
      onlineMs_ = nowMs;
    }
    if (nowMs - onlineMs_ >= FIRMWARE_HEALTHY_MS) return TRIAL_KEEP;
  } else {
    online_ = false;  // the 10 seconds start again
  }
  return nowMs - startMs_ >= FIRMWARE_TRIAL_MS ? TRIAL_GIVE_UP : TRIAL_NOTHING;
}
