/**
 * @file PageSend.cpp
 * @brief Sends the web page a piece at a time from the loop (see PageSend.h)
 *
 * @license MIT
 */

#include "PageSend.h"

void PageSend::begin(size_t headLength, size_t bodyLength, uint32_t nowMs) {
  busy_ = true;
  headLength_ = headLength;
  bodyLength_ = bodyLength;
  sent_ = 0;
  startMs_ = nowMs;
  lastTakenMs_ = nowMs;
}

PagePiece PageSend::next() const {
  PagePiece piece = { true, 0, 0 };
  if (sent_ < headLength_) {
    piece.from = sent_;
    piece.length = headLength_ - sent_;
  } else {
    piece.head = false;
    piece.from = sent_ - headLength_;
    piece.length = bodyLength_ - piece.from;
  }
  if (piece.length > PAGE_PIECE_MAX) piece.length = PAGE_PIECE_MAX;
  return piece;
}

void PageSend::took(size_t bytes, uint32_t nowMs) {
  if (bytes == 0) return;
  size_t left = headLength_ + bodyLength_ - sent_;
  sent_ += bytes < left ? bytes : left;
  lastTakenMs_ = nowMs;
}

bool PageSend::givesUp(uint32_t nowMs) const {
  return busy_ && (nowMs - lastTakenMs_ >= PAGE_STALL_MS || nowMs - startMs_ >= PAGE_MAX_MS);
}
