// Unit tests for the steps of a firmware upload request in lib/WifiLogic/FirmwareUpload:
// the refusals, the time limit, the percent and the answer at the end.
// They run on the PC: pio test -e native

#include <string.h>
#include <unity.h>

#include "FirmwareUpload.h"

// The board's own refusal text. The flow's texts are fixed texts.
static const char BOARD_ERROR[] = "The file is for another board.";

void setUp() {}
void tearDown() {}

static const uint32_t MAX_MS = 300000UL;

/** Writes down what the flow asks of the board */
class FakeBoard : public UploadBoard {
 public:
  uint16_t startStatus = 0, writeStatus = 0, finishStatus = 0;
  uint8_t starts = 0, writes = 0, finishes = 0, aborts = 0, answers = 0, restarts = 0;
  long startLength = 0;
  uint16_t answerStatus = 0;
  char answerText[64] = "";
  bool answerClosed = false;
  bool answerFixed = false;  // the text came as a fixed text, not from error()
  int8_t percents[110];
  uint8_t percentCount = 0;
  bool awake = false;
  bool ringing = false;
  uint8_t quiets = 0;

  uint16_t start(long length) override {
    starts++;
    startLength = length;
    return startStatus;
  }
  uint16_t write(const uint8_t*, size_t) override {
    writes++;
    return writeStatus;
  }
  uint16_t finish() override {
    finishes++;
    return finishStatus;
  }
  void abort() override { aborts++; }
  const char* error() override { return BOARD_ERROR; }
  void answer(uint16_t status, FlashText text, bool close) override {
    answer(status, flashAddress(text), close);
    answerFixed = true;
  }
  void answer(uint16_t status, const char* text, bool close) override {
    answers++;
    answerStatus = status;
    strncpy(answerText, text, sizeof(answerText) - 1);
    answerClosed = close;
    answerFixed = false;
  }
  void progress(int8_t percent) override {
    if (percentCount < sizeof(percents)) percents[percentCount++] = percent;
  }
  void stayAwake(bool on) override { awake = on; }
  void restartSoon() override { restarts++; }
  bool alarmRings() override { return ringing; }
  void quiet() override { quiets++; }
  int8_t lastPercent() const { return percentCount ? percents[percentCount - 1] : 99; }
};

static const uint8_t PIECE[16] = {};

static void assertAnswer(const FakeBoard& board, uint16_t status, const char* text, bool closed) {
  TEST_ASSERT_EQUAL_UINT8(1, board.answers);
  TEST_ASSERT_EQUAL_UINT16(status, board.answerStatus);
  TEST_ASSERT_EQUAL_STRING(text, board.answerText);
  TEST_ASSERT_EQUAL_MESSAGE(strcmp(text, BOARD_ERROR) != 0, board.answerFixed, "only error() is not a fixed text");
  TEST_ASSERT_EQUAL(closed, board.answerClosed);
}

static void test_good_upload_restarts_into_the_new_firmware() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  TEST_ASSERT_EQUAL_UINT8(1, board.starts);
  TEST_ASSERT_EQUAL(1000, board.startLength);
  TEST_ASSERT_TRUE(board.awake);
  TEST_ASSERT_EQUAL_UINT8(1, board.quiets);
  for (uint32_t done = 100; done <= 1000; done += 100) flow.piece(PIECE, 100, done, done);
  TEST_ASSERT_EQUAL_UINT8(10, board.writes);
  flow.end();
  TEST_ASSERT_EQUAL_UINT8(1, board.restarts);
  TEST_ASSERT_EQUAL_UINT8(0, board.aborts);
  TEST_ASSERT_EQUAL_UINT8(0, board.answers);
  // A sign in that ran out during the upload does not undo a written file
  flow.done(true, false);
  assertAnswer(board, 200, "Written. The clock restarts into the new firmware.", false);
}

static void test_refusals_at_the_first_piece_in_order() {
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.begin(1000, false, false, 0);
    assertAnswer(board, 404, "Not found", true);  // the hotspot comes first
    TEST_ASSERT_EQUAL_UINT8(0, board.starts);
    TEST_ASSERT_EQUAL_UINT8(1, board.aborts);
    TEST_ASSERT_EQUAL_INT8(-1, board.lastPercent());
    TEST_ASSERT_FALSE(board.awake);
  }
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.begin(1000, true, false, 0);
    assertAnswer(board, 403, "Enter the PIN first.", true);
    TEST_ASSERT_EQUAL_UINT8(0, board.starts);
  }
  {
    FakeBoard board;
    board.ringing = true;
    UploadFlow flow(board, MAX_MS);
    flow.begin(1000, true, true, 0);
    assertAnswer(board, 409, "An alarm is ringing. Stop it, then send the file again.", true);
    TEST_ASSERT_EQUAL_UINT8(0, board.starts);
    TEST_ASSERT_EQUAL_UINT8(0, board.quiets);  // the alarm sound goes on
    TEST_ASSERT_FALSE(board.awake);
  }
  {
    FakeBoard board;
    board.startStatus = 413;
    UploadFlow flow(board, MAX_MS);
    flow.begin(9000000, true, true, 0);
    assertAnswer(board, 413, "The file is for another board.", true);
    TEST_ASSERT_FALSE(board.awake);
    TEST_ASSERT_EQUAL_UINT8(0, board.quiets);
  }
}

static void test_refused_upload_reads_no_more_and_answers_once() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, false, 0);
  flow.piece(PIECE, 100, 100, 10);
  flow.end();
  flow.done(true, true);
  TEST_ASSERT_EQUAL_UINT8(0, board.writes);
  TEST_ASSERT_EQUAL_UINT8(0, board.finishes);
  TEST_ASSERT_EQUAL_UINT8(1, board.answers);
}

static void test_write_error_refuses_during_the_body() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  flow.piece(PIECE, 100, 100, 10);
  board.writeStatus = 400;
  flow.piece(PIECE, 100, 200, 20);
  assertAnswer(board, 400, "The file is for another board.", true);
  flow.piece(PIECE, 100, 300, 30);
  TEST_ASSERT_EQUAL_UINT8(2, board.writes);
  flow.done(true, true);
  TEST_ASSERT_EQUAL_UINT8(1, board.answers);
}

static void test_upload_that_takes_too_long() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 5000);
  flow.piece(PIECE, 100, 100, 5000 + MAX_MS - 1);
  TEST_ASSERT_EQUAL_UINT8(0, board.answers);
  flow.piece(PIECE, 100, 200, 5000 + MAX_MS);
  assertAnswer(board, 408, "The upload took too long.", true);
  TEST_ASSERT_EQUAL_UINT8(1, board.writes);
}

static void test_time_limit_across_the_millis_wrap() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  uint32_t start = 0xFFFFFFFFUL - 1000;
  flow.begin(1000, true, true, start);
  flow.piece(PIECE, 100, 100, start + 2000);  // after the wrap, well inside the limit
  TEST_ASSERT_EQUAL_UINT8(0, board.answers);
  TEST_ASSERT_EQUAL_UINT8(1, board.writes);
}

static void test_percent_only_when_it_changes() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  flow.piece(PIECE, 4, 4, 0);  // 0 %
  flow.piece(PIECE, 4, 8, 0);  // still 0 %
  flow.piece(PIECE, 2, 10, 0);  // 1 %
  flow.piece(PIECE, 990, 1000, 0);
  TEST_ASSERT_EQUAL_UINT8(3, board.percentCount);
  TEST_ASSERT_EQUAL_INT8(0, board.percents[0]);
  TEST_ASSERT_EQUAL_INT8(1, board.percents[1]);
  TEST_ASSERT_EQUAL_INT8(100, board.percents[2]);
}

static void test_percent_without_a_length_and_past_it() {
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.begin(-1, true, true, 0);  // the length is not known
    flow.piece(PIECE, 100, 5000, 0);
    TEST_ASSERT_EQUAL_UINT8(1, board.percentCount);
    TEST_ASSERT_EQUAL_INT8(0, board.lastPercent());
  }
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.begin(1000, true, true, 0);
    flow.piece(PIECE, 100, 1300, 0);  // more than it said: still 100, not a wrapped number
    TEST_ASSERT_EQUAL_INT8(100, board.lastPercent());
  }
}

static void test_d1_mini_tells_the_length_after_the_first_piece() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(0, true, true, 0);
  flow.setLength(2000);
  flow.piece(PIECE, 100, 1000, 0);
  TEST_ASSERT_EQUAL(0, board.startLength);
  TEST_ASSERT_EQUAL_INT8(50, board.lastPercent());
}

static void test_bad_file_at_the_end() {
  FakeBoard board;
  board.finishStatus = 422;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  flow.piece(PIECE, 100, 1000, 0);
  flow.end();
  TEST_ASSERT_EQUAL_UINT8(0, board.restarts);
  TEST_ASSERT_EQUAL_UINT8(1, board.aborts);
  TEST_ASSERT_FALSE(board.awake);
  flow.done(true, true);
  assertAnswer(board, 422, "The file is for another board.", false);
}

static void test_body_that_ends_without_the_last_piece() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  flow.piece(PIECE, 100, 100, 0);
  flow.done(true, true);
  assertAnswer(board, 500, "The file is for another board.", false);
  TEST_ASSERT_EQUAL_UINT8(1, board.aborts);
}

static void test_done_without_a_file() {
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.done(true, true);
    assertAnswer(board, 400, "No firmware file came.", false);
  }
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.done(true, false);
    assertAnswer(board, 403, "Enter the PIN first.", false);
  }
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.done(false, true);
    assertAnswer(board, 404, "Not found", false);
  }
  {
    FakeBoard board;
    UploadFlow flow(board, MAX_MS);
    flow.done(false, false);  // the hotspot comes before the PIN
    assertAnswer(board, 404, "Not found", false);
  }
}

static void test_second_file_in_one_form_is_refused() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  flow.piece(PIECE, 100, 1000, 0);
  flow.end();
  flow.begin(1000, true, true, 0);
  assertAnswer(board, 400, "Send one firmware file at a time.", true);
  TEST_ASSERT_EQUAL_UINT8(1, board.starts);
  TEST_ASSERT_EQUAL_UINT8(1, board.restarts);  // the first file still restarts the clock
}

static void test_broken_off_request_stops_once() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  flow.piece(PIECE, 100, 100, 0);
  flow.brokeOff();
  TEST_ASSERT_EQUAL_UINT8(1, board.aborts);
  TEST_ASSERT_FALSE(board.awake);
  flow.piece(PIECE, 100, 200, 0);
  TEST_ASSERT_EQUAL_UINT8(1, board.writes);
  flow.brokeOff();  // a refused or ended request is not stopped again
  TEST_ASSERT_EQUAL_UINT8(1, board.aborts);
}

static void test_next_request_starts_clean() {
  FakeBoard board;
  UploadFlow flow(board, MAX_MS);
  flow.begin(1000, true, true, 0);
  flow.piece(PIECE, 100, 1000, 0);
  flow.end();
  flow.done(true, true);
  flow.begin(1000, true, true, 0);  // a new request after the first one ended
  TEST_ASSERT_EQUAL_UINT8(2, board.starts);
  TEST_ASSERT_EQUAL_UINT8(1, board.answers);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_good_upload_restarts_into_the_new_firmware);
  RUN_TEST(test_refusals_at_the_first_piece_in_order);
  RUN_TEST(test_refused_upload_reads_no_more_and_answers_once);
  RUN_TEST(test_write_error_refuses_during_the_body);
  RUN_TEST(test_upload_that_takes_too_long);
  RUN_TEST(test_time_limit_across_the_millis_wrap);
  RUN_TEST(test_percent_only_when_it_changes);
  RUN_TEST(test_percent_without_a_length_and_past_it);
  RUN_TEST(test_d1_mini_tells_the_length_after_the_first_piece);
  RUN_TEST(test_bad_file_at_the_end);
  RUN_TEST(test_body_that_ends_without_the_last_piece);
  RUN_TEST(test_done_without_a_file);
  RUN_TEST(test_second_file_in_one_form_is_refused);
  RUN_TEST(test_broken_off_request_stops_once);
  RUN_TEST(test_next_request_starts_clean);
  return UNITY_END();
}
