// Unit tests for the firmware file check and the trial of a new firmware, in
// lib/WifiLogic/FirmwareFile.h. They run on the PC: pio test -e native

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "FirmwareFile.h"

void setUp() {}
void tearDown() {}

static const uint32_t SECOND = 1000UL;
static const uint32_t MINUTE = 60 * SECOND;
static const char WANT_S3[] = "GPSCLK-FW:esp32s3:";

// A made up firmware file: 0xE9 first, the app description magic at byte 32 when
// appDesc, filler, and then text (a tag) at `at`.
static size_t makeFile(uint8_t* file, size_t size, bool appDesc, const char* text, size_t at) {
  for (size_t i = 0; i < size; i++) file[i] = (uint8_t)(i * 7 + 3);
  file[0] = 0xE9;
  if (appDesc) {
    const uint8_t magic[] = { 0x32, 0x54, 0xCD, 0xAB };
    memcpy(file + 32, magic, sizeof(magic));
  } else {
    file[32] = 0;
  }
  if (text) memcpy(file + at, text, strlen(text) + 1);
  return size;
}

// Feeds the file in pieces of `piece` bytes, as the web server hands it over
static FirmwareProblem checkInPieces(const uint8_t* file, size_t size, size_t piece, const char* want, bool esp32) {
  FirmwareCheck check;
  check.begin(want, esp32);
  for (size_t at = 0; at < size; at += piece) {
    check.feed(file + at, size - at < piece ? size - at : piece);
    if (check.early() != FIRMWARE_OK) return check.early();
  }
  TEST_ASSERT_EQUAL_UINT32(size, check.bytes());
  return check.result();
}

void test_board_part_of_the_tag() {
  char out[FIRMWARE_TAG_MAX];
  TEST_ASSERT_EQUAL_UINT32(18, firmwareTagBoardPart("GPSCLK-FW:esp32s3:v1.2.0", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("GPSCLK-FW:esp32s3:", out);
  TEST_ASSERT_EQUAL_UINT32(18, firmwareTagBoardPart("GPSCLK-FW:d1_mini:dev", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("GPSCLK-FW:d1_mini:", out);
  TEST_ASSERT_EQUAL_UINT32(0, firmwareTagBoardPart("GPSCLK-FW:esp32s3", out, sizeof(out)));   // no colon after the board
  TEST_ASSERT_EQUAL_UINT32(0, firmwareTagBoardPart("GPSCLK-FW::v1", out, sizeof(out)));       // no board
  TEST_ASSERT_EQUAL_UINT32(0, firmwareTagBoardPart("OTHER-FW:esp32s3:v1", out, sizeof(out)));  // another start
  TEST_ASSERT_EQUAL_UINT32(0, firmwareTagBoardPart("GPSCLK-FW:esp32s3:v1", out, 18));         // one byte short
}

void test_esp32_file_with_the_tag_passes_in_any_pieces() {
  static uint8_t file[5000];
  size_t size = makeFile(file, sizeof(file), true, "GPSCLK-FW:esp32s3:v1.2.0", 3000);
  const size_t pieces[] = { 1, 7, 36, 1436, 5000 };
  for (size_t piece : pieces) {
    TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OK, checkInPieces(file, size, piece, WANT_S3, true));
  }
}

void test_tag_across_two_pieces_is_found() {
  static uint8_t file[3000];
  size_t size = makeFile(file, sizeof(file), true, "GPSCLK-FW:esp32s3:v1", 1430);
  // 1436 byte pieces split the tag after "GPSCLK"
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OK, checkInPieces(file, size, 1436, WANT_S3, true));
}

void test_tag_after_a_near_match_is_found() {
  static uint8_t file[600];
  size_t size = makeFile(file, sizeof(file), true, "GPSCLK-GPSCLK-FW:GPSCLK-FW:esp32s3:v1", 100);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OK, checkInPieces(file, size, 1, WANT_S3, true));
}

void test_file_for_another_board_is_refused() {
  static uint8_t file[600];
  size_t size = makeFile(file, sizeof(file), true, "GPSCLK-FW:esp32dev:v1.2.0", 100);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OTHER_BOARD, checkInPieces(file, size, 64, WANT_S3, true));
  // A board name that starts with this one is another board
  makeFile(file, sizeof(file), true, "GPSCLK-FW:esp32s3_4mb:v1", 100);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OTHER_BOARD, checkInPieces(file, size, 64, WANT_S3, true));
  makeFile(file, sizeof(file), true, "GPSCLK-FW:esp32s3:v1", 100);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OTHER_BOARD, checkInPieces(file, size, 64, "GPSCLK-FW:esp32s3_4mb:", true));
}

void test_file_without_a_tag_is_refused() {
  static uint8_t file[600];
  size_t size = makeFile(file, sizeof(file), true, nullptr, 0);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OTHER_BOARD, checkInPieces(file, size, 64, WANT_S3, true));
  // Only the start of a tag, as the search text itself is in a firmware
  makeFile(file, sizeof(file), true, "GPSCLK-FW:", 100);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OTHER_BOARD, checkInPieces(file, size, 64, WANT_S3, true));
}

void test_factory_file_is_refused_after_36_bytes() {
  static uint8_t file[600];
  // The factory file starts with the bootloader: 0xE9, but no app description at byte 32
  makeFile(file, sizeof(file), false, "GPSCLK-FW:esp32s3:v1", 300);
  FirmwareCheck check;
  check.begin(WANT_S3, true);
  check.feed(file, 35);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OK, check.early());
  check.feed(file + 35, 1);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_FACTORY, check.early());
  check.feed(file + 36, sizeof(file) - 36);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_FACTORY, check.result());
}

void test_blank_start_is_the_factory_file_on_the_esp32() {
  // The classic ESP32 and S2 factory files start with 0xFF up to the bootloader at 0x1000
  uint8_t file[] = { 0xFF, 0xFF, 0xFF, 0xFF };
  FirmwareCheck check;
  check.begin(WANT_S3, true);
  check.feed(file, 1);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_FACTORY, check.early());
  check.begin("GPSCLK-FW:d1_mini:", false);
  check.feed(file, sizeof(file));
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_NOT_FIRMWARE, check.result());
}

void test_other_file_is_refused_at_the_first_byte() {
  uint8_t file[] = { 'P', 'K', 3, 4 };
  FirmwareCheck check;
  check.begin(WANT_S3, true);
  check.feed(file, 1);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_NOT_FIRMWARE, check.early());
  check.feed(file + 1, 3);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_NOT_FIRMWARE, check.result());
}

void test_short_files_are_refused() {
  static uint8_t file[40];
  makeFile(file, sizeof(file), true, nullptr, 0);
  FirmwareCheck check;
  check.begin(WANT_S3, true);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_TOO_SHORT, check.result());  // nothing came
  check.feed(file, 20);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OK, check.early());
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_TOO_SHORT, check.result());
}

void test_esp8266_file_needs_no_app_description() {
  static uint8_t file[600];
  size_t size = makeFile(file, sizeof(file), false, "GPSCLK-FW:d1_mini:v1", 400);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OK, checkInPieces(file, size, 2048, "GPSCLK-FW:d1_mini:", false));
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OTHER_BOARD, checkInPieces(file, size, 2048, WANT_S3, false));
}

void test_too_long_want_finds_nothing() {
  static uint8_t file[600];
  const char* longWant = "GPSCLK-FW:a_board_name_that_is_far_too_long_to_fit:";
  size_t size = makeFile(file, sizeof(file), true, longWant, 100);
  TEST_ASSERT_EQUAL_UINT8(FIRMWARE_OTHER_BOARD, checkInPieces(file, size, 64, longWant, true));
}

void test_problem_texts() {
  TEST_ASSERT_EQUAL_STRING("", flashAddress(firmwareProblemText(FIRMWARE_OK)));
  const FirmwareProblem problems[] = { FIRMWARE_NOT_FIRMWARE, FIRMWARE_FACTORY, FIRMWARE_OTHER_BOARD, FIRMWARE_TOO_SHORT };
  for (FirmwareProblem problem : problems) TEST_ASSERT_TRUE(strlen(flashAddress(firmwareProblemText(problem))) > 10);
}

void test_file_fits() {
  TEST_ASSERT_FALSE(firmwareFits(0, 2031616));
  TEST_ASSERT_FALSE(firmwareFits(-1, 2031616));
  TEST_ASSERT_TRUE(firmwareFits(1, 2031616));
  TEST_ASSERT_TRUE(firmwareFits(2031616, 2031616));
  TEST_ASSERT_FALSE(firmwareFits(2031617, 2031616));
  TEST_ASSERT_FALSE(firmwareFits(1, 0));  // no app slot to write to
}

// Runs the trial from `from` to `to` in 1 second steps, online from `onlineFrom`.
// @return the first step that is not TRIAL_NOTHING, and its time in *at
static TrialStep runTrial(FirmwareTrial& trial, uint32_t from, uint32_t to, uint32_t onlineFrom, uint32_t* at) {
  for (uint32_t t = from; t - from <= to - from; t += SECOND) {
    TrialStep step = trial.update(t, t - from >= onlineFrom - from);
    if (step != TRIAL_NOTHING) {
      *at = t - from;
      return step;
    }
  }
  return TRIAL_NOTHING;
}

void test_no_trial_does_nothing() {
  FirmwareTrial trial;
  trial.begin(false, 0);
  uint32_t at = 0;
  TEST_ASSERT_EQUAL_UINT8(TRIAL_NOTHING, runTrial(trial, 0, 20 * MINUTE, 0, &at));
  TEST_ASSERT_FALSE(trial.onTrial());
}

void test_kept_after_10_seconds_online() {
  FirmwareTrial trial;
  trial.begin(true, 0);
  TEST_ASSERT_TRUE(trial.onTrial());
  uint32_t at = 0;
  TEST_ASSERT_EQUAL_UINT8(TRIAL_KEEP, runTrial(trial, 0, 20 * MINUTE, 5 * SECOND, &at));
  TEST_ASSERT_EQUAL_UINT32(15 * SECOND, at);
  trial.kept();
  TEST_ASSERT_FALSE(trial.onTrial());
  TEST_ASSERT_EQUAL_UINT8(TRIAL_NOTHING, trial.update(30 * MINUTE, true));
}

void test_keep_asked_again_until_kept() {
  // A mark that failed is tried again at the next update
  FirmwareTrial trial;
  trial.begin(true, 0);
  trial.update(0, true);
  TEST_ASSERT_EQUAL_UINT8(TRIAL_KEEP, trial.update(10 * SECOND, true));
  TEST_ASSERT_EQUAL_UINT8(TRIAL_KEEP, trial.update(11 * SECOND, true));
}

void test_wifi_drop_starts_the_10_seconds_again() {
  FirmwareTrial trial;
  trial.begin(true, 0);
  TEST_ASSERT_EQUAL_UINT8(TRIAL_NOTHING, trial.update(1 * SECOND, true));
  TEST_ASSERT_EQUAL_UINT8(TRIAL_NOTHING, trial.update(9 * SECOND, true));
  TEST_ASSERT_EQUAL_UINT8(TRIAL_NOTHING, trial.update(10 * SECOND, false));
  TEST_ASSERT_EQUAL_UINT8(TRIAL_NOTHING, trial.update(12 * SECOND, true));
  TEST_ASSERT_EQUAL_UINT8(TRIAL_NOTHING, trial.update(21 * SECOND, true));
  TEST_ASSERT_EQUAL_UINT8(TRIAL_KEEP, trial.update(22 * SECOND, true));
}

void test_never_online_gives_up_at_10_minutes() {
  FirmwareTrial trial;
  trial.begin(true, 0);
  uint32_t at = 0;
  TEST_ASSERT_EQUAL_UINT8(TRIAL_GIVE_UP, runTrial(trial, 0, 20 * MINUTE, UINT32_MAX, &at));
  TEST_ASSERT_EQUAL_UINT32(10 * MINUTE, at);
}

void test_second_wifi_try_is_in_time() {
  // The join gives up at 3 minutes and the hotspot tries again at 8 minutes
  // (WifiJoin.h). Joined at 8 minutes 10 seconds, the firmware is kept.
  FirmwareTrial trial;
  trial.begin(true, 0);
  uint32_t at = 0;
  TEST_ASSERT_EQUAL_UINT8(TRIAL_KEEP, runTrial(trial, 0, 20 * MINUTE, 8 * MINUTE + 10 * SECOND, &at));
  TEST_ASSERT_EQUAL_UINT32(8 * MINUTE + 20 * SECOND, at);
}

void test_online_too_late_gives_up() {
  FirmwareTrial trial;
  trial.begin(true, 0);
  uint32_t at = 0;
  TEST_ASSERT_EQUAL_UINT8(TRIAL_GIVE_UP, runTrial(trial, 0, 20 * MINUTE, 9 * MINUTE + 55 * SECOND, &at));
  TEST_ASSERT_EQUAL_UINT32(10 * MINUTE, at);
}

void test_trial_across_the_millis_wrap() {
  FirmwareTrial trial;
  const uint32_t start = UINT32_MAX - 4 * SECOND;
  trial.begin(true, start);
  uint32_t at = 0;
  TEST_ASSERT_EQUAL_UINT8(TRIAL_KEEP, runTrial(trial, start, start + 5 * MINUTE, start + 2 * SECOND, &at));
  TEST_ASSERT_EQUAL_UINT32(12 * SECOND, at);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_board_part_of_the_tag);
  RUN_TEST(test_esp32_file_with_the_tag_passes_in_any_pieces);
  RUN_TEST(test_tag_across_two_pieces_is_found);
  RUN_TEST(test_tag_after_a_near_match_is_found);
  RUN_TEST(test_file_for_another_board_is_refused);
  RUN_TEST(test_file_without_a_tag_is_refused);
  RUN_TEST(test_factory_file_is_refused_after_36_bytes);
  RUN_TEST(test_blank_start_is_the_factory_file_on_the_esp32);
  RUN_TEST(test_other_file_is_refused_at_the_first_byte);
  RUN_TEST(test_short_files_are_refused);
  RUN_TEST(test_esp8266_file_needs_no_app_description);
  RUN_TEST(test_too_long_want_finds_nothing);
  RUN_TEST(test_problem_texts);
  RUN_TEST(test_file_fits);
  RUN_TEST(test_no_trial_does_nothing);
  RUN_TEST(test_kept_after_10_seconds_online);
  RUN_TEST(test_keep_asked_again_until_kept);
  RUN_TEST(test_wifi_drop_starts_the_10_seconds_again);
  RUN_TEST(test_never_online_gives_up_at_10_minutes);
  RUN_TEST(test_second_wifi_try_is_in_time);
  RUN_TEST(test_online_too_late_gives_up);
  RUN_TEST(test_trial_across_the_millis_wrap);
  return UNITY_END();
}
