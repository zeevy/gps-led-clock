// Unit tests for the JSON writer in lib/WifiLogic/JsonOut. They run on the PC: pio test -e native

#include <string.h>
#include <unity.h>

#include "JsonOut.h"

void setUp() {}
void tearDown() {}

static void test_json_out_writes_nested_values_with_commas() {
  char buffer[160];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text("a", "x");
  out.number("n", -42);
  out.boolean("b", true);
  out.null("z");
  out.beginObject("o");
  out.number("k", 1);
  out.endObject();
  out.beginArray("list");
  out.number(nullptr, 1);
  out.text(nullptr, "two");
  out.beginObject();
  out.boolean("t", false);
  out.endObject();
  out.endArray();
  out.beginArray("empty");
  out.endArray();
  out.endObject();
  TEST_ASSERT_TRUE(out.ok());
  TEST_ASSERT_EQUAL_STRING(
    "{\"a\":\"x\",\"n\":-42,\"b\":true,\"z\":null,\"o\":{\"k\":1},\"list\":[1,\"two\",{\"t\":false}],\"empty\":[]}",
    buffer);
  TEST_ASSERT_EQUAL_UINT32(strlen(buffer), out.length());
}

static void test_json_out_escapes_text() {
  char buffer[64];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text("s", "a\"b\\c\n\x01" "\xC3\xA9");
  out.endObject();
  TEST_ASSERT_EQUAL_STRING("{\"s\":\"a\\\"b\\\\c\\u000a\\u0001\xC3\xA9\"}", buffer);
}

static void test_json_out_decimals() {
  char buffer[96];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.decimal("a", 17.385f);
  out.decimal("b", 78.0f);
  out.decimal("c", -33.8688f);
  out.decimal("d", -0.00004f);  // rounds to 0
  out.decimal("e", NAN);
  out.decimal("f", 0.5f);
  out.endObject();
  TEST_ASSERT_EQUAL_STRING("{\"a\":17.385,\"b\":78,\"c\":-33.8688,\"d\":0,\"e\":null,\"f\":0.5}", buffer);
}

static void test_json_out_says_when_it_does_not_fit() {
  char buffer[10];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text("long", "more than ten");
  out.endObject();
  TEST_ASSERT_FALSE(out.ok());
  TEST_ASSERT_EQUAL_UINT32(9, strlen(buffer));  // cut short, still ends with its end mark
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_json_out_writes_nested_values_with_commas);
  RUN_TEST(test_json_out_escapes_text);
  RUN_TEST(test_json_out_decimals);
  RUN_TEST(test_json_out_says_when_it_does_not_fit);
  return UNITY_END();
}
