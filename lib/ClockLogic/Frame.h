/**
 * @file Frame.h
 * @brief The picture on the 32x8 matrix, and the drawing the clock uses
 *
 * The frame is 8 rows of 4 bytes with the left pixel in the top bit, the same layout as
 * the frame field of /api/state. The drawing lights the same pixels as Adafruit GFX did
 * for the calls the clock makes. Drawing that falls off the matrix is cut off.
 *
 * @license MIT
 */

#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>

const int FRAME_WIDTH = 32;
const int FRAME_HEIGHT = 8;
const int FRAME_ROW_BYTES = FRAME_WIDTH / 8;
const int FRAME_BYTES = FRAME_ROW_BYTES * FRAME_HEIGHT;
const int PICTURE_SIZE = 8;  // a picture like the moon is 8x8

class Frame {
 public:
  /** @brief All pixels off */
  void clear();

  /** @brief Switches one pixel on or off */
  void setPixel(int x, int y, bool on);

  /** @brief Whether a pixel is on. Outside the matrix it is off. */
  bool pixel(int x, int y) const;

  /** @brief A filled rectangle. A width or height of 0 or less draws nothing. */
  void fillRect(int x, int y, int width, int height, bool on);

  /** @brief The outline of a rectangle, 1 pixel wide. A width or height of 0 or less draws nothing. */
  void drawRect(int x, int y, int width, int height, bool on);

  /**
   * @brief One letter with its top left corner at x, y. A letter the font does not have
   * draws as a space.
   * @param clearBehind true: the letter's 6x8 cell is cleared first, like the time digits.
   *                    false: only the lit pixels are drawn, like a scroll.
   */
  void letter(int x, int y, char c, bool clearBehind);

  /**
   * @brief A text from x, LETTER_WIDTH columns a letter, only the lit pixels
   * @param inFlash true for a text in flash, like F("HELLO")
   */
  void text(int x, int y, const char* text, bool inFlash);

  /** @brief A PICTURE_SIZE square picture, one byte a row with the left pixel in the top bit. Only the lit pixels are drawn. */
  void picture(int x, int y, const uint8_t rows[PICTURE_SIZE]);

  /** @brief The FRAME_BYTES bytes of the picture */
  const uint8_t* bytes() const {
    return data_;
  }

  /** @brief A bit for each row whose pixels changed since rowsSent(), bit 0 for the top row */
  uint8_t changedRows() const {
    return changed_;
  }

  /** @brief The matrix shows the frame now, so no row counts as changed */
  void rowsSent() {
    changed_ = 0;
  }

  /** @brief Every row counts as changed, so the next send has them all */
  void markAllRowsChanged() {
    changed_ = 0xFF;
  }

 private:
  uint8_t data_[FRAME_BYTES] = {};
  uint8_t changed_ = 0;
};

#endif // FRAME_H
