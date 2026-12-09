/**
 * @file FirmwareUpload.h
 * @brief The steps of one firmware upload request, POST /api/firmware (tested on the PC)
 *
 * The web server hands the file over in pieces. The first piece checks the hotspot and
 * the PIN, so a stranger's file is not read. A refusal during the body answers at once
 * and closes the connection, so the server reads no more. The done step runs after the
 * last piece and answers, unless the request was answered already.
 *
 * UploadBoard is what the flow needs from the board: the firmware writer (src/Firmware.h)
 * and the request it answers. The tests use a fake one.
 *
 * @license MIT
 */

#ifndef FIRMWARE_UPLOAD_H
#define FIRMWARE_UPLOAD_H

#include <stddef.h>
#include <stdint.h>

#include "FlashText.h"

class UploadBoard {
 public:
  /** @brief Gets ready for a file. 0, or the HTTP status of the refusal with the text in error(). */
  virtual uint16_t start(long length) = 0;
  /** @brief Writes one piece. 0, or the HTTP status of the refusal. */
  virtual uint16_t write(const uint8_t* data, size_t size) = 0;
  /** @brief Checks the whole file and sets it to start. 0, or the HTTP status. */
  virtual uint16_t finish() = 0;
  /** @brief Drops what is written */
  virtual void abort() = 0;
  /** @brief The text for the last refusal */
  virtual const char* error() = 0;
  /** @brief Answers the request with error(). close: the connection closes after the answer. */
  virtual void answer(uint16_t status, const char* text, bool close) = 0;
  /** @brief Answers the request with a fixed text */
  virtual void answer(uint16_t status, FlashText text, bool close) = 0;
  /** @brief The percent on the matrix, -1 shows the time again */
  virtual void progress(int8_t percent) = 0;
  /** @brief Keeps the radio on during the upload */
  virtual void stayAwake(bool on) = 0;
  /** @brief The clock restarts into the new firmware soon */
  virtual void restartSoon() = 0;
  /** @brief An alarm rings: a new firmware waits until it is stopped */
  virtual bool alarmRings() = 0;
  /** @brief Turns the buzzer off: nothing runs it while the file comes in */
  virtual void quiet() = 0;

 protected:
  ~UploadBoard() = default;
};

class UploadFlow {
 public:
  /** @param maxMs an upload that takes longer is refused */
  UploadFlow(UploadBoard& board, uint32_t maxMs) : board_(board), maxMs_(maxMs) {}

  /**
   * @brief The first piece of a file
   * @param length the whole body, for the progress, 0 or less when not known
   * @param onHome false while the hotspot is open, or for a request from another page (WebOrigin.h)
   */
  void begin(long length, bool onHome, bool signedIn, uint32_t nowMs);

  /** @brief The whole body, when the server tells it only after begin() */
  void setLength(uint32_t length) { length_ = length; }

  /** @param doneBytes the body read so far, with this piece */
  void piece(const uint8_t* data, size_t size, uint32_t doneBytes, uint32_t nowMs);

  /** @brief The last piece came */
  void end();

  /** @brief The request broke off */
  void brokeOff();

  /** @brief After the body: answers, unless a refusal answered already. Ready for the next request. */
  void done(bool onHome, bool signedIn);

 private:
  void stopped();
  void refuse(uint16_t status, const char* text);
  void refuse(uint16_t status, FlashText text);

  UploadBoard& board_;
  uint32_t maxMs_;
  bool started_ = false;   // a file began in this request
  bool answered_ = false;  // refused during the body: answered, and the connection closed
  bool written_ = false;   // the whole file is written and checked
  uint16_t status_ = 0;    // why it failed at the end, with the text in error()
  uint32_t startMs_ = 0;
  uint32_t length_ = 0;    // the whole body, for the progress, 0 when not known
  int8_t percent_ = -1;
};

#endif // FIRMWARE_UPLOAD_H
