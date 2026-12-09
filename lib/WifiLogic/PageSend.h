/**
 * @file PageSend.h
 * @brief Sends the web page a piece at a time from the loop (tested on the PC)
 *
 * The page is about 45 KB. Sent in one write, the loop waited until the phone had all of
 * it, so a phone on a weak link held the button and the alarm stop. Now each loop pass
 * offers the next piece, and the phone takes what it has room for. A reply is a head in
 * RAM (the HTTP status line and headers) and a body in flash (the page). A phone that
 * takes nothing for PAGE_STALL_MS, or is not done after PAGE_MAX_MS, is dropped.
 *
 * @license MIT
 */

#ifndef PAGE_SEND_H
#define PAGE_SEND_H

#include <stddef.h>
#include <stdint.h>

const uint32_t PAGE_STALL_MS = 10000;  // nothing taken for this long: the phone has gone
const uint32_t PAGE_MAX_MS = 60000;    // longer than a page takes on the weakest link that still works
const size_t PAGE_PIECE_MAX = 4096;    // the most offered in one loop pass

/** @brief The next bytes to offer: from the head or from the body, at a place, this many */
struct PagePiece {
  bool head;
  size_t from;
  size_t length;
};

class PageSend {
 public:
  /** @brief Starts a reply of a head and a body */
  void begin(size_t headLength, size_t bodyLength, uint32_t nowMs);

  /** @brief A reply is under way */
  bool busy() const { return busy_; }

  /** @brief What to offer next, at most PAGE_PIECE_MAX bytes. Length 0 when all is sent. */
  PagePiece next() const;

  /** @brief The phone took this many bytes of the last piece */
  void took(size_t bytes, uint32_t nowMs);

  /** @brief All of the reply is sent */
  bool done() const { return busy_ && sent_ == headLength_ + bodyLength_; }

  /** @brief The phone took nothing for PAGE_STALL_MS, or the reply took longer than PAGE_MAX_MS */
  bool givesUp(uint32_t nowMs) const;

  /** @brief Frees it for the next reply */
  void end() { busy_ = false; }

 private:
  bool busy_ = false;
  size_t headLength_ = 0;
  size_t bodyLength_ = 0;
  size_t sent_ = 0;
  uint32_t startMs_ = 0;
  uint32_t lastTakenMs_ = 0;
};

#endif // PAGE_SEND_H
