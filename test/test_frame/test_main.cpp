// Unit tests for lib/ClockLogic/Frame and Font: the screens of the clock, drawn with the
// same calls as the display code, give the frames recorded from the matrix, and so does
// every letter. They run on the PC: pio test -e native

#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "ClockLogic.h"
#include "Frame.h"
#include "ScrollPlan.h"


// ============================================================================
// THE RECORDED FRAMES
// ============================================================================

struct Recorded {
  char name[40];
  unsigned step;
  uint8_t bytes[FRAME_BYTES];
  bool checked;
};

static Recorded recorded[200];
static int recordedCount = 0;

static int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// One frame a line: the screen, the write number and 64 hex digits. # starts a note.
static void test_load_the_recorded_frames() {
  FILE* file = fopen(FRAMES_FILE, "r");
  TEST_ASSERT_NOT_NULL_MESSAGE(file, FRAMES_FILE);
  char line[200], hex[80];
  while (fgets(line, sizeof(line), file)) {
    if (line[0] == '#' || line[0] == '\n') continue;
    TEST_ASSERT_LESS_THAN_INT_MESSAGE(200, recordedCount, "more frames than the test keeps");
    Recorded& r = recorded[recordedCount];
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, sscanf(line, "%39s %u %79s", r.name, &r.step, hex), line);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(FRAME_BYTES * 2, strlen(hex), line);
    for (int i = 0; i < FRAME_BYTES; i++) {
      int high = hexDigit(hex[i * 2]), low = hexDigit(hex[i * 2 + 1]);
      TEST_ASSERT_TRUE_MESSAGE(high >= 0 && low >= 0, line);
      r.bytes[i] = (uint8_t)(high << 4 | low);
    }
    r.checked = false;
    recordedCount++;
  }
  fclose(file);
}

static void printFrame(const uint8_t* bytes) {
  for (int y = 0; y < FRAME_HEIGHT; y++) {
    for (int x = 0; x < FRAME_WIDTH; x++) putchar(bytes[y * FRAME_ROW_BYTES + x / 8] & (0x80 >> (x % 8)) ? '#' : '.');
    putchar('\n');
  }
}

static Frame frame;

// The frame now must be the one recorded for this screen and write number
static void expectFrame(const char* name, unsigned step) {
  char message[64];
  snprintf(message, sizeof(message), "%s %u", name, step);
  Recorded* found = nullptr;
  for (int i = 0; i < recordedCount && !found; i++) {
    if (strcmp(recorded[i].name, name) == 0 && recorded[i].step == step) found = &recorded[i];
  }
  TEST_ASSERT_NOT_NULL_MESSAGE(found, message);
  found->checked = true;
  if (memcmp(found->bytes, frame.bytes(), FRAME_BYTES) != 0) {
    printf("%s, recorded:\n", message);
    printFrame(found->bytes);
    printf("drawn:\n");
    printFrame(frame.bytes());
  }
  TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(found->bytes, frame.bytes(), FRAME_BYTES, message);
}

// Where the display code sends the frame to the matrix. While a screen is named, every
// writeEvery-th write is checked, as the recording printed them.
static const char* writeName = nullptr;
static unsigned writeStep = 0;
static unsigned writeEvery = 1;

static void startWrites(const char* name, unsigned every) {
  writeName = name;
  writeEvery = every;
  writeStep = 0;
}

void setUp() {}

// A failed check leaves its screen named
void tearDown() {
  writeName = nullptr;
}

static void write() {
  if (writeName && writeStep % writeEvery == 0) expectFrame(writeName, writeStep);
  writeStep++;
}

// ============================================================================
// THE CLOCK, AS THE DISPLAY CODE DRAWS IT
// ============================================================================

// The left edge of each digit of the time
const int HOUR_TENS_X = 1;
const int HOUR_ONES_X = 7;
const int MINUTE_TENS_X = 18;
const int MINUTE_ONES_X = 25;

static TimeDigits shownDigits;
static bool colonOn = false;

// The colon is a 2x2 block. In 12 hour time the bottom right pixel shows PM.
static void drawColonAndPm(bool colon, bool is24h, uint8_t hour) {
  if (!is24h) frame.setPixel(FRAME_WIDTH - 1, FRAME_HEIGHT - 1, hour >= 12);
  frame.fillRect(14, 3, 2, 2, colon);
}

// The old digit moves down and out while the new one comes in from the top
static void slideDigit(char oldDigit, char newDigit, int x) {
  for (int y = 0; y <= FRAME_HEIGHT; y++) {
    frame.letter(x, y - FRAME_HEIGHT, newDigit, true);
    frame.letter(x, y, oldDigit, true);
    write();
  }
}

static void drawClock(uint8_t hour, uint8_t minute, bool is24h) {
  TimeDigits digits = toDigits(hour, minute, 0, is24h);
  if (digits.minOnes != shownDigits.minOnes) slideDigit(shownDigits.minOnes, digits.minOnes, MINUTE_ONES_X);
  if (digits.minTens != shownDigits.minTens) slideDigit(shownDigits.minTens, digits.minTens, MINUTE_TENS_X);
  if (digits.hourOnes != shownDigits.hourOnes) slideDigit(shownDigits.hourOnes, digits.hourOnes, HOUR_ONES_X);
  if (digits.hourTens != shownDigits.hourTens) slideDigit(shownDigits.hourTens, digits.hourTens, HOUR_TENS_X);
  shownDigits = digits;
  drawColonAndPm(colonOn, is24h, hour);
  write();
  colonOn = !colonOn;
}

static void drawRingingClock(uint8_t hour, uint8_t minute) {
  frame.clear();
  colonOn = !colonOn;
  if (colonOn) {
    TimeDigits digits = toDigits(hour, minute, 0, true);
    frame.letter(HOUR_TENS_X, 0, digits.hourTens, true);
    frame.letter(HOUR_ONES_X, 0, digits.hourOnes, true);
    frame.letter(MINUTE_TENS_X, 0, digits.minTens, true);
    frame.letter(MINUTE_ONES_X, 0, digits.minOnes, true);
    drawColonAndPm(true, true, hour);
  }
  write();
  shownDigits = TimeDigits();
}

// The whole time drawn again, with the colon on and then off
static void checkFace(const char* onName, const char* offName, uint8_t hour, uint8_t minute, bool is24h) {
  shownDigits = TimeDigits();
  colonOn = true;
  drawClock(hour, minute, is24h);
  expectFrame(onName, 0);
  drawClock(hour, minute, is24h);
  expectFrame(offName, 0);
}

// 12:59 drawn whole, then every write of the slides to the next minute
static void checkSlide(const char* name, bool is24h) {
  shownDigits = TimeDigits();
  colonOn = true;
  drawClock(12, 59, is24h);
  startWrites(name, 1);
  drawClock(13, 0, is24h);
  writeName = nullptr;
}

// The screens one after the other in one frame, as recorded: a screen keeps the pixels
// the one before it left, like the PM dot
static void test_clock_faces_slides_and_ringing() {
  checkFace("clock-24h-13:05-colon-on", "clock-24h-13:05-colon-off", 13, 5, true);
  checkFace("clock-24h-00:07-colon-on", "clock-24h-00:07-colon-off", 0, 7, true);
  checkFace("clock-12h-13:05-pm-colon-on", "clock-12h-13:05-pm-colon-off", 13, 5, false);
  checkFace("clock-12h-09:41-am-colon-on", "clock-12h-09:41-am-colon-off", 9, 41, false);
  checkSlide("slide-24h-12:59-to-13:00", true);
  TEST_ASSERT_EQUAL_UINT(28, writeStep);  // 3 digits of 9 steps, then the colon
  checkSlide("slide-12h-12:59-to-01:00", false);
  TEST_ASSERT_EQUAL_UINT(37, writeStep);  // 4 digits

  colonOn = false;
  drawRingingClock(8, 15);
  expectFrame("ringing-08:15-on", 0);
  drawRingingClock(8, 15);
  expectFrame("ringing-08:15-off", 0);
}

// ============================================================================
// SCROLLS
// ============================================================================

// Each step clears the frame and draws the text, and the picture after it, one column
// further left. holdName: the frame where the scroll pauses with the picture is checked.
static void scroll(const char* text, bool inFlash, const uint8_t* icon, const char* holdName) {
  ScrollLayout layout = scrollLayout(text, (int)strlen(text), icon != nullptr, FRAME_WIDTH, MOON_ICON_SIZE);
  for (int x = FRAME_WIDTH; x >= -layout.width; x--) {
    frame.clear();
    frame.text(x, 0, text, inFlash);
    if (icon) frame.picture(x + layout.iconOffset, 0, icon);
    write();
    if (x == layout.holdX && holdName) expectFrame(holdName, 0);
  }
}

static void test_scrolls() {
  startWrites("scroll-HI", 1);
  scroll("HI", true, nullptr, nullptr);
  TEST_ASSERT_EQUAL_UINT(51, writeStep);  // from column 32 until the text and a blank letter have left

  startWrites("countdown-every-8", 8);
  scroll("12 DAYS TO CHRISTMAS", false, nullptr, nullptr);
  writeName = nullptr;
}

static void test_moon_scroll_pauses() {
  for (uint32_t phase = 0; phase < 65536; phase += 8192) {
    char text[24], name[24];
    uint8_t icon[MOON_ICON_SIZE];
    formatMoonPhase(text, sizeof(text), (uint16_t)phase);
    buildMoonIcon((uint16_t)phase, icon);
    snprintf(name, sizeof(name), "moon-%u-pause", (unsigned)phase);
    scroll(text, false, icon, name);
  }
}

// ============================================================================
// THE FIRMWARE BAR, THE LETTERS AND THE SPARKLE
// ============================================================================

static void test_firmware_bar() {
  const int percents[] = { 0, 37, 100 };
  for (int percent : percents) {
    frame.clear();
    frame.drawRect(0, 1, FRAME_WIDTH, 6, true);
    frame.fillRect(1, 2, (FRAME_WIDTH - 2) * percent / 100, 4, true);
    char name[16];
    snprintf(name, sizeof(name), "firmware-%d", percent);
    expectFrame(name, 0);
  }
}

static void test_every_letter() {
  for (int c = FONT_FIRST; c <= FONT_LAST; c += 5) {
    char text[6] = "";
    for (int i = 0; i < 5 && c + i <= FONT_LAST; i++) text[i] = (char)(c + i);
    frame.clear();
    frame.text(1, 0, text, false);
    char name[16];
    snprintf(name, sizeof(name), "letters-%d", c);
    expectFrame(name, 0);
  }
}

// The C library random numbers the ESP32 gives after randomSeed()
static uint64_t randomNext = 0;

static uint32_t newlibRandom() {
  randomNext = randomNext * 6364136223846793005ULL + 1;
  return (uint32_t)(randomNext >> 32) & 0x7fffffff;
}

static void test_start_sparkle() {
  frame.clear();
  randomNext = 12345;
  startWrites("sparkle-seed-12345-every-32", 32);
  for (int i = 0; i < FRAME_WIDTH * FRAME_HEIGHT; i++) {
    int x = (int)(newlibRandom() % FRAME_WIDTH);
    int y = (int)(newlibRandom() % FRAME_HEIGHT);
    frame.setPixel(x, y, true);
    write();
  }
  writeName = nullptr;
  expectFrame("sparkle-seed-12345-end", 255);
}

static void test_every_recorded_frame_was_checked() {
  TEST_ASSERT_EQUAL_INT(185, recordedCount);
  for (int i = 0; i < recordedCount; i++) {
    char message[64];
    snprintf(message, sizeof(message), "%s %u", recorded[i].name, recorded[i].step);
    TEST_ASSERT_TRUE_MESSAGE(recorded[i].checked, message);
  }
}

// ============================================================================
// THE DRAWING ITSELF
// ============================================================================

static void test_drawing_off_the_matrix_is_cut_off() {
  frame.clear();
  frame.setPixel(-1, 0, true);
  frame.setPixel(FRAME_WIDTH, 0, true);
  frame.setPixel(0, -1, true);
  frame.setPixel(0, FRAME_HEIGHT, true);
  frame.fillRect(-5, -5, 3, 3, true);
  frame.letter(FRAME_WIDTH, 0, 'A', true);
  frame.letter(-LETTER_WIDTH, 0, 'A', true);
  frame.text(0, FRAME_HEIGHT, "HELLO", false);
  const uint8_t blank[FRAME_BYTES] = {};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(blank, frame.bytes(), FRAME_BYTES);
  TEST_ASSERT_FALSE(frame.pixel(-1, 0));
  TEST_ASSERT_FALSE(frame.pixel(FRAME_WIDTH, 0));

  frame.fillRect(30, 6, 5, 5, true);  // only the 2x2 part on the matrix
  TEST_ASSERT_TRUE(frame.pixel(30, 6));
  TEST_ASSERT_TRUE(frame.pixel(31, 7));
  TEST_ASSERT_EQUAL_HEX8(0x03, frame.bytes()[FRAME_BYTES - 1]);
  TEST_ASSERT_EQUAL_HEX8(0x03, frame.bytes()[FRAME_BYTES - 1 - FRAME_ROW_BYTES]);
}

static void test_empty_rectangles_draw_nothing() {
  frame.clear();
  frame.fillRect(3, 3, 0, 4, true);
  frame.fillRect(3, 3, 4, -1, true);
  frame.drawRect(3, 3, 0, 4, true);
  frame.drawRect(3, 3, 4, 0, true);
  const uint8_t blank[FRAME_BYTES] = {};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(blank, frame.bytes(), FRAME_BYTES);
}

// A letter the font does not have draws as a space: with clearBehind its cell is cleared
static void test_letter_the_font_does_not_have() {
  frame.clear();
  frame.fillRect(0, 0, FRAME_WIDTH, FRAME_HEIGHT, true);
  frame.letter(0, 0, (char)200, true);
  frame.letter(10, 0, '\n', false);
  for (int x = 0; x < FRAME_WIDTH; x++) {
    for (int y = 0; y < FRAME_HEIGHT; y++) TEST_ASSERT_EQUAL(x >= LETTER_WIDTH, frame.pixel(x, y));
  }
}

// Only rows whose pixels really changed count, until the rows are sent
static void test_changed_rows() {
  frame.clear();
  frame.rowsSent();
  frame.setPixel(3, 2, true);
  TEST_ASSERT_EQUAL_HEX8(0x04, frame.changedRows());
  frame.rowsSent();
  frame.setPixel(3, 2, true);  // already on
  frame.setPixel(-1, 2, true);  // off the matrix
  TEST_ASSERT_EQUAL_HEX8(0x00, frame.changedRows());
  frame.fillRect(0, 6, 2, 2, true);
  TEST_ASSERT_EQUAL_HEX8(0xC0, frame.changedRows());
  frame.rowsSent();
  frame.clear();  // only the lit rows change
  TEST_ASSERT_EQUAL_HEX8(0xC4, frame.changedRows());
  frame.rowsSent();
  frame.clear();
  TEST_ASSERT_EQUAL_HEX8(0x00, frame.changedRows());
  frame.markAllRowsChanged();
  TEST_ASSERT_EQUAL_HEX8(0xFF, frame.changedRows());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_load_the_recorded_frames);
  RUN_TEST(test_clock_faces_slides_and_ringing);
  RUN_TEST(test_scrolls);
  RUN_TEST(test_moon_scroll_pauses);
  RUN_TEST(test_firmware_bar);
  RUN_TEST(test_every_letter);
  RUN_TEST(test_start_sparkle);
  RUN_TEST(test_every_recorded_frame_was_checked);
  RUN_TEST(test_drawing_off_the_matrix_is_cut_off);
  RUN_TEST(test_empty_rectangles_draw_nothing);
  RUN_TEST(test_letter_the_font_does_not_have);
  RUN_TEST(test_changed_rows);
  return UNITY_END();
}
