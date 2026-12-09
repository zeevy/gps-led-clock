/**
 * @file FirmwareFile.h
 * @brief Checks a firmware file from the web page as it comes in, and times the trial
 * of a new firmware on the ESP32 (tested on the PC)
 *
 * FirmwareCheck reads each piece of the file and refuses it when:
 * - the first byte is not 0xE9, which starts every ESP32 and ESP8266 firmware file,
 * - on the ESP32, the app description (magic 0xABCD5432) is not at byte 32, right after
 *   the first segment header. The factory file starts with the bootloader instead, or
 *   with 0xFF on the classic ESP32 and the S2, so it is refused, as it would not start
 *   from an app slot.
 * - the file does not have this board's tag, "GPSCLK-FW:<board>:<version>". Every build
 *   of this clock has its tag (src/Firmware.cpp), so a file for another board or from
 *   another project is refused.
 *
 * FirmwareTrial times the trial of a new ESP32 firmware: see src/Firmware.h.
 *
 * @license MIT
 */

#ifndef FIRMWARE_FILE_H
#define FIRMWARE_FILE_H

#include <stddef.h>
#include <stdint.h>

#include "FlashText.h"

#define FIRMWARE_TAG_START "GPSCLK-FW:"

const uint8_t FIRMWARE_TAG_MAX = 48;  // the longest "GPSCLK-FW:<board>:" this checks for

enum FirmwareProblem : uint8_t {
  FIRMWARE_OK,
  FIRMWARE_NOT_FIRMWARE,  // the first byte is not 0xE9
  FIRMWARE_FACTORY,       // ESP32: 0xFF first, or no app description at byte 32, as in the factory file
  FIRMWARE_OTHER_BOARD,   // the end came without this board's tag
  FIRMWARE_TOO_SHORT,     // the end came before the header
};

/** @brief What the page and the reply say for each problem */
FlashText firmwareProblemText(FirmwareProblem problem);

/**
 * @brief The board's part of a tag: "GPSCLK-FW:esp32s3:" from "GPSCLK-FW:esp32s3:v1.2.0"
 * @return its length, or 0 when the tag has no board part or it does not fit
 */
size_t firmwareTagBoardPart(const char* tag, char* out, size_t size);

class FirmwareCheck {
 public:
  /**
   * @param want what the file must have, from firmwareTagBoardPart()
   * @param esp32 true: also check for the app description
   */
  void begin(const char* want, bool esp32);

  void feed(const uint8_t* data, size_t length);

  /** @brief A problem the first bytes show already. FIRMWARE_OK while they look right. */
  FirmwareProblem early() const;

  /** @brief At the end of the file: the first bytes and the tag */
  FirmwareProblem result() const;

  uint32_t bytes() const { return seen_; }

 private:
  static const uint8_t HEAD = 36;  // up to the end of the app description magic

  char want_[FIRMWARE_TAG_MAX];
  uint8_t wantLength_ = 0;
  uint8_t back_[FIRMWARE_TAG_MAX];  // where the search goes on after a mismatch
  uint8_t matched_ = 0;
  bool found_ = false;
  bool esp32_ = false;
  uint8_t head_[HEAD];
  uint32_t seen_ = 0;
};

/** @return true for a length above 0 that is at most max */
bool firmwareFits(long length, uint32_t max);

const uint32_t FIRMWARE_TRIAL_MS = 10 * 60 * 1000UL;  // a new ESP32 firmware has this long to prove itself
const uint32_t FIRMWARE_HEALTHY_MS = 10 * 1000UL;     // online this long proves it

enum TrialStep : uint8_t {
  TRIAL_NOTHING,  // no trial, or not decided yet
  TRIAL_KEEP,     // it proved itself: mark it good, then call kept()
  TRIAL_GIVE_UP,  // the time is up: restart, and the old firmware comes back
};

/**
 * @brief The trial of a new ESP32 firmware. Rules from #27: it is kept once it has been
 * online on the home Wi-Fi for FIRMWARE_HEALTHY_MS. That proves the next update can
 * still reach it. FIRMWARE_TRIAL_MS holds a second try at the Wi-Fi (WifiJoin.h): the
 * join gives up at 3 minutes, and the hotspot tries again at 8 minutes.
 */
class FirmwareTrial {
 public:
  void begin(bool onTrial, uint32_t nowMs);

  /** @param online joined the home network */
  TrialStep update(uint32_t nowMs, bool online);

  /** @brief It is marked good */
  void kept() { onTrial_ = false; }

  bool onTrial() const { return onTrial_; }

 private:
  bool onTrial_ = false;
  uint32_t startMs_ = 0;
  bool online_ = false;
  uint32_t onlineMs_ = 0;  // when it came online
};

#endif  // FIRMWARE_FILE_H
