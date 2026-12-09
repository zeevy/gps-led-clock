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
  out.text(F("a"), "x");
  out.number(F("n"), -42);
  out.boolean(F("b"), true);
  out.null(F("z"));
  out.beginObject(F("o"));
  out.number(F("k"), 1);
  out.endObject();
  out.beginArray(F("list"));
  out.number(nullptr, 1);
  out.text(nullptr, "two");
  out.beginObject();
  out.boolean(F("t"), false);
  out.endObject();
  out.endArray();
  out.beginArray(F("empty"));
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
  out.text(F("s"), "a\"b\\c\n\x01" "\xC3\xA9");
  out.endObject();
  TEST_ASSERT_EQUAL_STRING("{\"s\":\"a\\\"b\\\\c\\u000a\\u0001\xC3\xA9\"}", buffer);
}

static void test_json_out_writes_fixed_values_and_none_as_empty() {
  char buffer[64];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text(F("state"), F("online"));
  out.text(F("error"), static_cast<FlashText>(nullptr));
  out.text(F("ram"), static_cast<const char*>(nullptr));
  out.beginArray(F("ops"));
  out.text(nullptr, F("Sun"));
  out.endArray();
  out.endObject();
  TEST_ASSERT_EQUAL_STRING("{\"state\":\"online\",\"error\":\"\",\"ram\":\"\",\"ops\":[\"Sun\"]}", buffer);
}

static void test_json_out_decimals() {
  char buffer[96];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.decimal(F("a"), 17.385f);
  out.decimal(F("b"), 78.0f);
  out.decimal(F("c"), -33.8688f);
  out.decimal(F("d"), -0.00004f);  // rounds to 0
  out.decimal(F("e"), NAN);
  out.decimal(F("f"), 0.5f);
  out.endObject();
  TEST_ASSERT_EQUAL_STRING("{\"a\":17.385,\"b\":78,\"c\":-33.8688,\"d\":0,\"e\":null,\"f\":0.5}", buffer);
}

static void test_json_out_says_when_it_does_not_fit() {
  char buffer[10];
  JsonOut out(buffer, sizeof(buffer));
  out.beginObject();
  out.text(F("long"), "more than ten");
  out.endObject();
  TEST_ASSERT_FALSE(out.ok());
  TEST_ASSERT_EQUAL_UINT32(9, strlen(buffer));  // cut short, still ends with its end mark
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_json_out_writes_nested_values_with_commas);
  RUN_TEST(test_json_out_escapes_text);
  RUN_TEST(test_json_out_writes_fixed_values_and_none_as_empty);
  RUN_TEST(test_json_out_decimals);
  RUN_TEST(test_json_out_says_when_it_does_not_fit);
  return UNITY_END();
}
