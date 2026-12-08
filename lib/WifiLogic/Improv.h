/**
 * @file Improv.h
 * @brief Improv Wi-Fi on the serial port: reads the frames the install page sends and
 * builds the replies (tested on the PC)
 *
 * Right after the install page (ESP Web Tools) writes the firmware, it sends the Wi-Fi
 * name and password over the same USB cable, so the clock joins without the setup
 * hotspot. Each frame is "IMPROV", version 1, a type, a length, the data and a checksum:
 * the low 8 bits of the sum of all bytes before it. A line end follows each frame.
 * The spec: https://www.improv-wifi.com/serial/
 *
 * The test commands of the serial monitor (config.h) never have a capital I, so any 'I'
 * may start a frame. The other bytes go on to the command reader.
 *
 * @license MIT
 */

#ifndef IMPROV_H
#define IMPROV_H

#include <stddef.h>
#include <stdint.h>

#include "Settings.h"
#include "WifiJoin.h"

const uint8_t IMPROV_DATA_MAX = 128;           // the longest data: the Wi-Fi settings take at most 100 bytes
const uint32_t IMPROV_BYTE_GAP_MS = 500;       // a frame that stops this long is dropped
// The page hears "unable to connect" after this. The new network is tried as a retry, which
// opens the hotspot after WIFI_RETRY_MS. The old network is back 1 s after the limit, so
// the limit ends 2 s before that.
const uint32_t IMPROV_JOIN_LIMIT_MS = WIFI_RETRY_MS - 2000;
const uint32_t IMPROV_SETTLE_MS = 1000;        // see ImprovJoinWatch

// Frame types
const uint8_t IMPROV_CURRENT_STATE = 0x01;
const uint8_t IMPROV_ERROR_STATE = 0x02;
const uint8_t IMPROV_RPC = 0x03;
const uint8_t IMPROV_RPC_RESULT = 0x04;

// States
const uint8_t IMPROV_READY = 0x02;
const uint8_t IMPROV_PROVISIONING = 0x03;
const uint8_t IMPROV_PROVISIONED = 0x04;

// Errors
const uint8_t IMPROV_NO_ERROR = 0x00;
const uint8_t IMPROV_BAD_RPC = 0x01;
const uint8_t IMPROV_UNKNOWN_RPC = 0x02;
const uint8_t IMPROV_CANNOT_CONNECT = 0x03;

// Commands
const uint8_t IMPROV_WIFI_SETTINGS = 0x01;
const uint8_t IMPROV_GET_STATE = 0x02;
const uint8_t IMPROV_GET_INFO = 0x03;
const uint8_t IMPROV_GET_NETWORKS = 0x04;

enum ImprovFeed : uint8_t {
  IMPROV_NOT_MINE,  // not part of a frame: the byte goes to the command reader
  IMPROV_TAKEN,     // part of a frame that is not whole yet, or of a frame that was dropped
  IMPROV_FRAME,     // a whole frame with a good checksum: see type() and data()
  IMPROV_BAD_SUM,   // a whole frame with a wrong checksum
};

/** @brief Reads frames one byte at a time, into a buffer of a fixed size */
class ImprovReader {
 public:
  ImprovFeed feed(uint8_t byte, uint32_t nowMs);

  // The last frame, until the next byte
  uint8_t type() const { return frame_[7]; }
  uint8_t length() const { return frame_[8]; }
  const uint8_t* data() const { return frame_ + 9; }

 private:
  ImprovFeed start(uint8_t byte);

  uint8_t frame_[9 + IMPROV_DATA_MAX];
  uint8_t at_ = 0;  // bytes of the frame so far, 0 = no frame
  uint8_t sum_ = 0;
  uint32_t lastMs_ = 0;
};

struct ImprovCommand {
  uint8_t id;
  char ssid[WIFI_NAME_SIZE];          // for IMPROV_WIFI_SETTINGS
  char password[WIFI_PASSWORD_SIZE];  // for IMPROV_WIFI_SETTINGS
};

/**
 * @brief Reads the data of an RPC frame: the command, the length of the rest, and for
 * IMPROV_WIFI_SETTINGS the name and the password, each with its length first
 * @return false when the length byte does not match, or the name or the password is too
 * long, empty (the name) or has a 0 byte
 */
bool improvParseCommand(const uint8_t* data, uint8_t length, ImprovCommand* command);

/**
 * @brief Writes one frame with its checksum and a line end
 * @return its length, or 0 when it does not fit in size
 */
size_t improvFrame(uint8_t* out, size_t size, uint8_t type, const uint8_t* data, uint8_t length);

/**
 * @brief Writes the data of an RPC result: the command, the length of the rest, then
 * each text with its length first
 * @return its length, or 0 when it does not fit in size or in the 255 bytes of a frame
 */
size_t improvResult(uint8_t* out, size_t size, uint8_t command, const char* const* texts, uint8_t count);

enum ImprovJoin : uint8_t { IMPROV_JOIN_WAIT, IMPROV_JOIN_DONE, IMPROV_JOIN_FAILED };

/**
 * @brief Waits for the clock to join the network the page sent
 *
 * Joined counts only IMPROV_SETTLE_MS after the new login is in use. Until then the
 * board can still show online on the old network: the drop from it comes a moment
 * after the new join starts. A real join takes longer than that anyway.
 */
class ImprovJoinWatch {
 public:
  void start(uint32_t nowMs);
  /**
   * @param pending the new login is not in use yet
   * @param online the board is on a network
   */
  ImprovJoin update(uint32_t nowMs, bool pending, bool online);

 private:
  uint32_t startMs_ = 0;
  uint32_t usedMs_ = 0;  // when the new login came into use
  bool used_ = false;
};

#endif // IMPROV_H
