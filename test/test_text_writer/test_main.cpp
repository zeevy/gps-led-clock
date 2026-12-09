// Unit tests for the text writer in lib/ClockLogic/TextWriter. They run on the PC: pio test -e native

#include <unity.h>

#include "FlashTables.h"
#include "TextWriter.h"

void setUp() {}
void tearDown() {}

static void test_text_writer() {
  char buf[8];
  TextWriter text(buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("", buf);  // empty from the start
  text.addFlash(FLASH_TEXT("AB"));
  text.addChar('-');
  text.addNumber(7, 2);
  TEST_ASSERT_EQUAL_STRING("AB-07", buf);
  text.addNumber(12345);  // only 2 more fit
  TEST_ASSERT_EQUAL_STRING("AB-0712", buf);
  text.addChar('X');
  TEST_ASSERT_EQUAL_STRING("AB-0712", buf);
}

static void test_text_writer_numbers() {
  char buf[16];
  TextWriter zero(buf, sizeof(buf));
  zero.addNumber(0);
  TEST_ASSERT_EQUAL_STRING("0", buf);

  TextWriter biggest(buf, sizeof(buf));
  biggest.addNumber(4294967295UL);
  TEST_ASSERT_EQUAL_STRING("4294967295", buf);

  TextWriter padded(buf, sizeof(buf));
  padded.addNumber(2026, 4);
  padded.addNumber(5, 3);
  padded.addNumber(123, 2);  // longer than minDigits: all digits
  TEST_ASSERT_EQUAL_STRING("2026005123", buf);
}

static void test_text_writer_tiny_buffers() {
  char buf[2] = { 'Q', 'Q' };
  TextWriter one(buf, 1);
  one.addFlash(FLASH_TEXT("ABC"));
  TEST_ASSERT_EQUAL_CHAR('\0', buf[0]);  // room only for the end mark
  TEST_ASSERT_EQUAL_CHAR('Q', buf[1]);

  buf[0] = 'Q';
  TextWriter none(buf, 0);
  none.addFlash(FLASH_TEXT("ABC"));
  none.addNumber(42);
  TEST_ASSERT_EQUAL_CHAR('Q', buf[0]);  // size 0 writes nothing
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_text_writer);
  RUN_TEST(test_text_writer_numbers);
  RUN_TEST(test_text_writer_tiny_buffers);
  return UNITY_END();
}
