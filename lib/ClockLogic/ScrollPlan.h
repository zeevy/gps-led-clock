/**
 * @file ScrollPlan.h
 * @brief How a text scrolls across the matrix, and which info turn comes next
 *
 * Where a picture goes after the text and where the scroll pauses with it, and the
 * order of the info turns after the date. The display code does the drawing.
 *
 * @license MIT
 */

#ifndef SCROLL_PLAN_H
#define SCROLL_PLAN_H

#include <limits.h>
#include <stdint.h>
#include <string.h>

/** 5x7 font: 5 columns per letter plus 1 blank column */
const int LETTER_WIDTH = 6;

/** @brief The columns of one scroll. The text start moves from the right edge of the screen to -width. */
struct ScrollLayout {
  int width;       // the scroll ends when the text start is this far left of the screen
  int iconOffset;  // where the picture starts, counted from the text start
  int holdX;       // the text start for the pause with the picture on screen, INT_MIN for none
};

/**
 * @brief The layout of a scroll. A text without a picture has a blank letter after it
 * and does not pause. With a picture after the text, like the moon phase, the scroll
 * pauses when the picture is at the right edge and the last word is centred in the
 * space left of it.
 *
 * At the pause the word before the last one is off screen. The space before the last
 * word is LETTER_WIDTH wide, and for a last word of 2 or more letters it starts at most
 * LETTER_WIDTH from the left edge.
 * @param text read only when a picture follows it
 * @param withIcon true when a picture of iconSize columns follows the text
 */
inline ScrollLayout scrollLayout(const char* text, int textChars, bool withIcon, int screenWidth, int iconSize) {
  int textWidth = textChars * LETTER_WIDTH;
  ScrollLayout layout = { textWidth + LETTER_WIDTH, 0, INT_MIN };
  if (withIcon) {
    const char* lastSpace = strrchr(text, ' ');
    int lastWordChars = (int)strlen(lastSpace ? lastSpace + 1 : text);
    int lastWordOffset = textWidth - lastWordChars * LETTER_WIDTH;  // where the last word starts in the text
    int spaceLeftOfIcon = screenWidth - iconSize;
    int lastWordPixels = lastWordChars * LETTER_WIDTH - 1;           // without the blank column of its last letter
    int lastWordScreenX = (spaceLeftOfIcon - lastWordPixels) / 2;  // centred in the space left of the picture
    layout.holdX = lastWordScreenX - lastWordOffset;
    layout.iconOffset = spaceLeftOfIcon - layout.holdX;
    layout.width = layout.iconOffset + iconSize;
  }
  return layout;
}

/** @brief The info turns after the date, in their order */
enum InfoTurn : uint8_t { INFO_MOON, INFO_SUN, INFO_SATS, INFO_COUNTDOWNS, INFO_TURNS };

/**
 * @brief Shows the info turn after `turn` and sets `turn` to it. show(turn) scrolls it,
 * or returns false when the turn has nothing to show: then the next turn is tried, at
 * most INFO_TURNS tries. When none shows, `turn` ends where it started.
 */
template <typename Show>
void showNextInfoTurn(uint8_t& turn, Show show) {
  for (uint8_t tries = 0; tries < INFO_TURNS; tries++) {
    turn = (turn + 1) % INFO_TURNS;
    if (show(turn)) return;
  }
}

#endif // SCROLL_PLAN_H
