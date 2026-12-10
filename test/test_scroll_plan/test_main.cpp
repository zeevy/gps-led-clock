// Unit tests for lib/ClockLogic/ScrollPlan: where the moon picture goes, where the scroll
// pauses, and the order of the info turns. They run on the PC: pio test -e native

#include <string.h>
#include <unity.h>

#include "ClockLogic.h"
#include "ScrollPlan.h"

void setUp() {}
void tearDown() {}

static const int SCREEN = 32;  // 4 modules of 8 columns

static void test_text_without_a_picture() {
  ScrollLayout layout = scrollLayout(nullptr, 5, false, SCREEN, MOON_ICON_SIZE);  // the text is not read
  TEST_ASSERT_EQUAL_INT(36, layout.width);  // the text and one blank letter
  TEST_ASSERT_EQUAL_INT(0, layout.iconOffset);
  TEST_ASSERT_EQUAL_INT(INT_MIN, layout.holdX);  // no pause
}

static void test_moon_text_layout() {
  ScrollLayout layout = scrollLayout("FULL MOON 100%", 14, true, SCREEN, MOON_ICON_SIZE);
  TEST_ASSERT_EQUAL_INT(-61, layout.holdX);       // "100%" starts at column -1 at the pause, the blank column of the 1
  TEST_ASSERT_EQUAL_INT(85, layout.iconOffset);   // the picture one column after the text's last blank column
  TEST_ASSERT_EQUAL_INT(93, layout.width);

  layout = scrollLayout("NEW MOON 0%", 11, true, SCREEN, MOON_ICON_SIZE);
  TEST_ASSERT_EQUAL_INT(-49, layout.holdX);      // "0%" starts at column 5 at the pause
  TEST_ASSERT_EQUAL_INT(67, layout.iconOffset);  // the picture at column 18, 6 columns from the right edge
  TEST_ASSERT_EQUAL_INT(75, layout.width);
}

// For every text the moon scroll can show: the picture comes two blank columns after the
// last word, at the pause the two are centred on the screen, and the word before is off screen
static void test_every_moon_text_pauses_with_the_last_word_and_picture_centred() {
  char last[24] = "";
  uint16_t texts = 0;
  for (uint32_t phase = 0; phase < 65536; phase++) {
    char text[24];
    formatMoonPhase(text, sizeof(text), (uint16_t)phase);
    if (strcmp(text, last) == 0) continue;
    strcpy(last, text);
    texts++;

    int chars = (int)strlen(text);
    ScrollLayout layout = scrollLayout(text, chars, true, SCREEN, MOON_ICON_SIZE);
    const char* lastWord = strrchr(text, ' ') + 1;
    int lastWordStart = layout.holdX + (int)(lastWord - text) * LETTER_WIDTH;  // on screen at the pause
    int lastWordEnd = lastWordStart + (int)strlen(lastWord) * LETTER_WIDTH - 2;  // its last lit column
    int iconStart = layout.holdX + layout.iconOffset;  // on screen at the pause

    TEST_ASSERT_EQUAL_INT_MESSAGE(lastWordEnd + 3, iconStart, text);  // two blank columns between
    int leftGap = lastWordStart, rightGap = SCREEN - (iconStart + MOON_ICON_SIZE);
    // All on screen. Only "100%" starts at column -1, and the 1 is blank there.
    TEST_ASSERT_TRUE_MESSAGE(leftGap >= 0 || (leftGap == -1 && strcmp(lastWord, "100%") == 0), text);
    TEST_ASSERT_TRUE_MESSAGE(rightGap >= 0, text);
    TEST_ASSERT_INT_WITHIN_MESSAGE(1, leftGap, rightGap, text);
    TEST_ASSERT_TRUE_MESSAGE(lastWordStart - LETTER_WIDTH - 2 < 0, text);  // the word before is off screen
    TEST_ASSERT_EQUAL_INT_MESSAGE(layout.iconOffset + MOON_ICON_SIZE, layout.width, text);
    TEST_ASSERT_TRUE_MESSAGE(layout.holdX <= SCREEN && layout.holdX >= -layout.width, text);  // the pause comes
  }
  TEST_ASSERT_EQUAL_UINT16(209, texts);  // the text changes this many times in one moon cycle
}

// The fake turns: a bit of `turnsWithSomething` set when that turn has something to show
static uint8_t turnsWithSomething = 0;
static char tried[64];

static bool fakeShow(uint8_t turn) {
  static const char* const NAMES[] = { "moon", "sun", "sats", "countdowns" };
  if (tried[0] != '\0') strcat(tried, " ");
  strcat(tried, NAMES[turn]);
  return turnsWithSomething & (1 << turn);
}

static const char* nextTurn(uint8_t& turn) {
  tried[0] = '\0';
  showNextInfoTurn(turn, fakeShow);
  return tried;
}

static void test_info_turns_go_in_order() {
  turnsWithSomething = 0x0F;
  uint8_t turn = INFO_COUNTDOWNS;  // as after a start: the first turn is the moon
  TEST_ASSERT_EQUAL_STRING("moon", nextTurn(turn));
  TEST_ASSERT_EQUAL_STRING("sun", nextTurn(turn));
  TEST_ASSERT_EQUAL_STRING("sats", nextTurn(turn));
  TEST_ASSERT_EQUAL_STRING("countdowns", nextTurn(turn));
  TEST_ASSERT_EQUAL_STRING("moon", nextTurn(turn));
  TEST_ASSERT_EQUAL_UINT8(INFO_MOON, turn);
}

static void test_info_turn_with_nothing_passes_to_the_next() {
  turnsWithSomething = (1 << INFO_MOON) | (1 << INFO_SATS);  // no sun times, no countdowns
  uint8_t turn = INFO_MOON;
  TEST_ASSERT_EQUAL_STRING("sun sats", nextTurn(turn));
  TEST_ASSERT_EQUAL_UINT8(INFO_SATS, turn);
  TEST_ASSERT_EQUAL_STRING("countdowns moon", nextTurn(turn));
  TEST_ASSERT_EQUAL_UINT8(INFO_MOON, turn);

  turnsWithSomething = 0;  // the loop still ends, where it started
  TEST_ASSERT_EQUAL_STRING("sun sats countdowns moon", nextTurn(turn));
  TEST_ASSERT_EQUAL_UINT8(INFO_MOON, turn);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_text_without_a_picture);
  RUN_TEST(test_moon_text_layout);
  RUN_TEST(test_every_moon_text_pauses_with_the_last_word_and_picture_centred);
  RUN_TEST(test_info_turns_go_in_order);
  RUN_TEST(test_info_turn_with_nothing_passes_to_the_next);
  return UNITY_END();
}
