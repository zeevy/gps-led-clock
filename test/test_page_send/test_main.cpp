// Unit tests for lib/WifiLogic/PageSend: the web page sent a piece at a time, the head first,
// and a phone that stops taking it dropped. They run on the PC: pio test -e native

#include <unity.h>

#include "PageSend.h"

void setUp() {}
void tearDown() {}

static const size_t HEAD = 150;
static const size_t BODY = 45559;

static void test_nothing_is_busy_at_the_start() {
  PageSend page;
  TEST_ASSERT_FALSE(page.busy());
  TEST_ASSERT_FALSE(page.done());
  TEST_ASSERT_FALSE(page.givesUp(1000000));
}

static void test_the_head_goes_first_then_the_body() {
  PageSend page;
  page.begin(HEAD, BODY, 0);
  TEST_ASSERT_TRUE(page.busy());
  PagePiece piece = page.next();
  TEST_ASSERT_TRUE(piece.head);
  TEST_ASSERT_EQUAL_UINT32(0, piece.from);
  TEST_ASSERT_EQUAL_UINT32(HEAD, piece.length);  // the head alone, not head and body together
  page.took(HEAD, 1);
  piece = page.next();
  TEST_ASSERT_FALSE(piece.head);
  TEST_ASSERT_EQUAL_UINT32(0, piece.from);
  TEST_ASSERT_EQUAL_UINT32(PAGE_PIECE_MAX, piece.length);  // never more than a piece per pass
}

static void test_a_part_taken_goes_on_from_where_it_stopped() {
  PageSend page;
  page.begin(HEAD, BODY, 0);
  page.took(100, 1);  // part of the head
  PagePiece piece = page.next();
  TEST_ASSERT_TRUE(piece.head);
  TEST_ASSERT_EQUAL_UINT32(100, piece.from);
  TEST_ASSERT_EQUAL_UINT32(HEAD - 100, piece.length);
  page.took(HEAD - 100 + 700, 2);  // more than the head was offered: counts into the body
  piece = page.next();
  TEST_ASSERT_FALSE(piece.head);
  TEST_ASSERT_EQUAL_UINT32(700, piece.from);
}

static void test_done_after_every_byte() {
  PageSend page;
  page.begin(HEAD, BODY, 0);
  size_t sent = 0;
  uint32_t now = 0;
  while (!page.done()) {
    PagePiece piece = page.next();
    TEST_ASSERT_TRUE(piece.length > 0);
    page.took(piece.length, ++now);
    sent += piece.length;
  }
  TEST_ASSERT_EQUAL_UINT32(HEAD + BODY, sent);
  TEST_ASSERT_EQUAL_UINT32(0, page.next().length);
  page.took(50, now);  // a stray count past the end changes nothing
  TEST_ASSERT_EQUAL_UINT32(0, page.next().length);
  TEST_ASSERT_TRUE(page.done());
}

static void test_a_phone_that_takes_nothing_is_dropped() {
  PageSend page;
  page.begin(HEAD, BODY, 0);
  page.took(0, 5000);  // nothing taken: the wait goes on from the start
  TEST_ASSERT_FALSE(page.givesUp(PAGE_STALL_MS - 1));
  TEST_ASSERT_TRUE(page.givesUp(PAGE_STALL_MS));
}

static void test_each_take_starts_the_wait_again() {
  PageSend page;
  page.begin(HEAD, BODY, 0);
  page.took(10, 9000);
  TEST_ASSERT_FALSE(page.givesUp(9000 + PAGE_STALL_MS - 1));
  TEST_ASSERT_TRUE(page.givesUp(9000 + PAGE_STALL_MS));
}

static void test_a_phone_that_takes_too_long_is_dropped() {
  PageSend page;
  page.begin(HEAD, BODY, 0);
  for (uint32_t now = 1000; now < PAGE_MAX_MS; now += 1000) page.took(1, now);  // a trickle
  TEST_ASSERT_FALSE(page.givesUp(PAGE_MAX_MS - 1));
  TEST_ASSERT_TRUE(page.givesUp(PAGE_MAX_MS));
}

static void test_times_across_the_millis_wrap() {
  PageSend page;
  uint32_t start = 0xFFFFFFFFUL - 2000;
  page.begin(HEAD, BODY, start);
  TEST_ASSERT_FALSE(page.givesUp(start + PAGE_STALL_MS - 1));  // past the wrap
  TEST_ASSERT_TRUE(page.givesUp(start + PAGE_STALL_MS));
}

static void test_end_frees_it_and_begin_starts_over() {
  PageSend page;
  page.begin(HEAD, BODY, 0);
  page.took(500, 1);
  page.end();
  TEST_ASSERT_FALSE(page.busy());
  TEST_ASSERT_FALSE(page.done());
  TEST_ASSERT_FALSE(page.givesUp(1000000));
  page.begin(HEAD, BODY, 2000);
  PagePiece piece = page.next();
  TEST_ASSERT_TRUE(piece.head);
  TEST_ASSERT_EQUAL_UINT32(0, piece.from);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_is_busy_at_the_start);
  RUN_TEST(test_the_head_goes_first_then_the_body);
  RUN_TEST(test_a_part_taken_goes_on_from_where_it_stopped);
  RUN_TEST(test_done_after_every_byte);
  RUN_TEST(test_a_phone_that_takes_nothing_is_dropped);
  RUN_TEST(test_each_take_starts_the_wait_again);
  RUN_TEST(test_a_phone_that_takes_too_long_is_dropped);
  RUN_TEST(test_times_across_the_millis_wrap);
  RUN_TEST(test_end_frees_it_and_begin_starts_over);
  return UNITY_END();
}
