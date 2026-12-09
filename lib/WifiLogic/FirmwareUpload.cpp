/**
 * @file FirmwareUpload.cpp
 * @brief The steps of one firmware upload request (see FirmwareUpload.h)
 *
 * @license MIT
 */

#include "FirmwareUpload.h"

/** An upload that does not end in a restart: drop what is written, and show the time again */
void UploadFlow::stopped() {
  board_.abort();
  board_.progress(-1);
  board_.stayAwake(false);
}

void UploadFlow::refuse(uint16_t status, const char* text) {
  answered_ = true;
  stopped();
  board_.answer(status, text, true);
}

void UploadFlow::refuse(uint16_t status, FlashText text) {
  answered_ = true;
  stopped();
  board_.answer(status, text, true);
}

void UploadFlow::begin(long length, bool onHome, bool signedIn, uint32_t nowMs) {
  bool again = written_;
  started_ = true;
  answered_ = false;
  status_ = 0;
  percent_ = -1;
  if (!onHome) return refuse(404, F("Not found"));
  if (!signedIn) return refuse(403, F("Enter the PIN first."));
  // A second file in one form: the first is written already
  if (again) return refuse(400, F("Send one firmware file at a time."));
  // The loop waits for the whole file, so the alarm could not be stopped until the restart
  if (board_.alarmRings()) return refuse(409, F("An alarm is ringing. Stop it, then send the file again."));
  length_ = length > 0 ? (uint32_t)length : 0;
  uint16_t status = board_.start(length);
  if (status != 0) return refuse(status, board_.error());
  startMs_ = nowMs;
  board_.quiet();  // a chime or reminder beep would hold its tone until the end
  board_.stayAwake(true);
}

void UploadFlow::piece(const uint8_t* data, size_t size, uint32_t doneBytes, uint32_t nowMs) {
  if (!started_ || answered_) return;
  if (nowMs - startMs_ >= maxMs_) return refuse(408, F("The upload took too long."));
  uint16_t status = board_.write(data, size);
  if (status != 0) return refuse(status, board_.error());
  uint64_t percent = length_ > 0 ? (uint64_t)doneBytes * 100 / length_ : 0;
  if (percent > 100) percent = 100;
  if ((int8_t)percent != percent_) {
    percent_ = (int8_t)percent;
    board_.progress(percent_);
  }
}

void UploadFlow::end() {
  if (!started_ || answered_) return;
  status_ = board_.finish();
  written_ = status_ == 0;
  if (!written_) {
    stopped();
    return;
  }
  // The new firmware is set to start. The clock restarts into it even when the
  // request then fails and done() never runs.
  board_.restartSoon();
}

void UploadFlow::brokeOff() {
  if (started_ && !answered_) stopped();
  started_ = false;
  answered_ = false;
  written_ = false;
}

void UploadFlow::done(bool onHome, bool signedIn) {
  bool started = started_;
  bool answered = answered_;
  bool written = written_;
  started_ = false;
  answered_ = false;
  written_ = false;
  if (answered) return;
  // The PIN was checked at the first piece. A sign in that ran out during the
  // upload does not undo a file that is written and set to start.
  if (written) {
    board_.answer(200, F("Written. The clock restarts into the new firmware."), false);
    return;
  }
  stopped();
  if (!onHome) return board_.answer(404, F("Not found"), false);
  if (!signedIn) return board_.answer(403, F("Enter the PIN first."), false);
  if (!started) return board_.answer(400, F("No firmware file came."), false);  // a form without a file
  board_.answer(status_ != 0 ? status_ : 500, board_.error(), false);
}
