// Unit tests for the Improv Wi-Fi frames in lib/ClockLogic: reading what the install
// page sends, the replies, and the wait for the join.
// They run on the PC: pio test -e native

#include <string.h>
#include <unity.h>

#include "Improv.h"

void setUp() {}
void tearDown() {}

// The Wi-Fi settings example of the spec, as a whole frame. The checksum 0xC1 was worked
// out apart from this code.
static const uint8_t SPEC_DATA[] = {
  0x01, 0x1E, 0x0C, 'M', 'y', 'W', 'i', 'r', 'e', 'l', 'e', 's', 's', 'A', 'P',
  0x10, 'm', 'y', 's', 'e', 'c', 'u', 'r', 'e', 'p', 'a', 's', 's', 'w', 'o', 'r', 'd',
};

static size_t specFrame(uint8_t* out) {
  static const uint8_t TOP[] = { 'I', 'M', 'P', 'R', 'O', 'V', 0x01, IMPROV_RPC, sizeof(SPEC_DATA) };
  memcpy(out, TOP, sizeof(TOP));
  memcpy(out + sizeof(TOP), SPEC_DATA, sizeof(SPEC_DATA));
  out[sizeof(TOP) + sizeof(SPEC_DATA)] = 0xC1;
  return sizeof(TOP) + sizeof(SPEC_DATA) + 1;
}

// Feeds bytes 1 ms apart. @return what the last byte gave
static ImprovFeed feedAll(ImprovReader& reader, const uint8_t* bytes, size_t count, uint32_t* nowMs) {
  ImprovFeed last = IMPROV_NOT_MINE;
  for (size_t i = 0; i < count; i++) last = reader.feed(bytes[i], (*nowMs)++);
  return last;
}

void test_reads_the_spec_example() {
  ImprovReader reader;
  uint8_t frame[64];
  size_t length = specFrame(frame);
  uint32_t now = 1000;
  for (size_t i = 0; i + 1 < length; i++) TEST_ASSERT_EQUAL(IMPROV_TAKEN, reader.feed(frame[i], now++));
  TEST_ASSERT_EQUAL(IMPROV_FRAME, reader.feed(frame[length - 1], now));
  TEST_ASSERT_EQUAL_HEX8(IMPROV_RPC, reader.type());
  TEST_ASSERT_EQUAL(sizeof(SPEC_DATA), reader.length());

  ImprovCommand command;
  TEST_ASSERT_TRUE(improvParseCommand(reader.data(), reader.length(), &command));
  TEST_ASSERT_EQUAL_HEX8(IMPROV_WIFI_SETTINGS, command.id);
  TEST_ASSERT_EQUAL_STRING("MyWirelessAP", command.ssid);
  TEST_ASSERT_EQUAL_STRING("mysecurepassword", command.password);
}

void test_wrong_checksum_is_reported() {
  ImprovReader reader;
  uint8_t frame[64];
  size_t length = specFrame(frame);
  frame[length - 1] ^= 0x01;
  uint32_t now = 0;
  TEST_ASSERT_EQUAL(IMPROV_BAD_SUM, feedAll(reader, frame, length, &now));
}

void test_test_commands_are_not_taken() {
  ImprovReader reader;
  const char* line = "t 06:29:50\nd 2026-12-07\ng\n";
  for (uint32_t i = 0; line[i]; i++) TEST_ASSERT_EQUAL(IMPROV_NOT_MINE, reader.feed(line[i], i));
}

void test_other_version_is_dropped_and_the_next_frame_read() {
  ImprovReader reader;
  uint8_t frame[64];
  size_t length = specFrame(frame);
  uint32_t now = 0;
  frame[6] = 0x02;
  feedAll(reader, frame, 6, &now);
  TEST_ASSERT_EQUAL(IMPROV_NOT_MINE, reader.feed(frame[6], now++));  // goes to the command reader
  frame[6] = 0x01;
  TEST_ASSERT_EQUAL(IMPROV_FRAME, feedAll(reader, frame, length, &now));
}

void test_longer_data_than_the_buffer_is_dropped() {
  ImprovReader reader;
  const uint8_t top[] = { 'I', 'M', 'P', 'R', 'O', 'V', 0x01, IMPROV_RPC };
  uint32_t now = 0;
  feedAll(reader, top, sizeof(top), &now);
  TEST_ASSERT_EQUAL(IMPROV_NOT_MINE, reader.feed(IMPROV_DATA_MAX + 1, now++));
  for (uint8_t i = 0; i < 200; i++) TEST_ASSERT_EQUAL(IMPROV_NOT_MINE, reader.feed(0x00, now++));
}

void test_an_i_inside_a_broken_header_starts_again() {
  ImprovReader reader;
  uint8_t frame[64];
  size_t length = specFrame(frame);
  uint32_t now = 0;
  feedAll(reader, frame, 3, &now);  // "IMP", then a new frame
  TEST_ASSERT_EQUAL(IMPROV_FRAME, feedAll(reader, frame, length, &now));
}

void test_a_frame_that_stops_is_dropped() {
  ImprovReader reader;
  uint8_t frame[64];
  size_t length = specFrame(frame);
  uint32_t now = 0;
  feedAll(reader, frame, 20, &now);
  now += IMPROV_BYTE_GAP_MS;
  TEST_ASSERT_EQUAL(IMPROV_FRAME, feedAll(reader, frame, length, &now));

  // Just under the gap, the frame goes on
  feedAll(reader, frame, 20, &now);
  now += IMPROV_BYTE_GAP_MS - 2;
  TEST_ASSERT_EQUAL(IMPROV_FRAME, feedAll(reader, frame + 20, length - 20, &now));
}

void test_reads_a_frame_across_the_millis_wrap() {
  ImprovReader reader;
  uint8_t frame[64];
  size_t length = specFrame(frame);
  uint32_t now = 0xFFFFFFF0UL;
  TEST_ASSERT_EQUAL(IMPROV_FRAME, feedAll(reader, frame, length, &now));
}

void test_builds_a_state_frame() {
  const uint8_t expected[] = { 'I', 'M', 'P', 'R', 'O', 'V', 0x01, 0x01, 0x01, 0x02, 0xE2, '\n' };
  uint8_t out[16];
  uint8_t state = IMPROV_READY;
  TEST_ASSERT_EQUAL(sizeof(expected), improvFrame(out, sizeof(out), IMPROV_CURRENT_STATE, &state, 1));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, out, sizeof(expected));
  TEST_ASSERT_EQUAL(0, improvFrame(out, sizeof(expected) - 1, IMPROV_CURRENT_STATE, &state, 1));
}

void test_builds_the_device_info_result() {
  const char* texts[] = { "gps-led-clock", "v1.2.0", "ESP32-S3", "gps-clock-1a2b" };
  uint8_t data[64];
  size_t length = improvResult(data, sizeof(data), IMPROV_GET_INFO, texts, 4);
  TEST_ASSERT_EQUAL(47, length);
  TEST_ASSERT_EQUAL_HEX8(IMPROV_GET_INFO, data[0]);
  TEST_ASSERT_EQUAL(45, data[1]);
  TEST_ASSERT_EQUAL(13, data[2]);
  TEST_ASSERT_EQUAL_MEMORY("gps-led-clock", data + 3, 13);
  TEST_ASSERT_EQUAL(6, data[16]);
  TEST_ASSERT_EQUAL_MEMORY("v1.2.0", data + 17, 6);

  uint8_t frame[80];
  size_t frameLength = improvFrame(frame, sizeof(frame), IMPROV_RPC_RESULT, data, (uint8_t)length);
  TEST_ASSERT_EQUAL(58, frameLength);
  TEST_ASSERT_EQUAL_HEX8(0x8A, frame[frameLength - 2]);  // worked out apart from this code
}

void test_result_that_does_not_fit_is_refused() {
  char longText[200];
  memset(longText, 'a', sizeof(longText) - 1);
  longText[sizeof(longText) - 1] = '\0';
  const char* texts[] = { longText, longText };
  uint8_t data[512];
  TEST_ASSERT_EQUAL(0, improvResult(data, sizeof(data), IMPROV_GET_NETWORKS, texts, 2));  // over 255
  TEST_ASSERT_EQUAL(0, improvResult(data, 100, IMPROV_GET_NETWORKS, texts, 1));           // over size
  TEST_ASSERT_EQUAL(2, improvResult(data, sizeof(data), IMPROV_GET_NETWORKS, texts, 0));  // the empty end of a scan
  TEST_ASSERT_EQUAL(0, data[1]);
}

void test_a_built_frame_reads_back() {
  const char* texts[] = { "Home", "-61", "YES" };
  uint8_t data[32];
  size_t length = improvResult(data, sizeof(data), IMPROV_GET_NETWORKS, texts, 3);
  uint8_t frame[48];
  size_t frameLength = improvFrame(frame, sizeof(frame), IMPROV_RPC_RESULT, data, (uint8_t)length);
  ImprovReader reader;
  uint32_t now = 0;
  TEST_ASSERT_EQUAL(IMPROV_FRAME, feedAll(reader, frame, frameLength - 1, &now));  // without the line end
  TEST_ASSERT_EQUAL(length, reader.length());
  TEST_ASSERT_EQUAL_MEMORY(data, reader.data(), length);
  TEST_ASSERT_EQUAL(IMPROV_NOT_MINE, reader.feed('\n', now));
}

void test_other_commands_parse_without_a_login() {
  ImprovCommand command;
  const uint8_t state[] = { IMPROV_GET_STATE, 0x00 };
  TEST_ASSERT_TRUE(improvParseCommand(state, sizeof(state), &command));
  TEST_ASSERT_EQUAL_HEX8(IMPROV_GET_STATE, command.id);
  TEST_ASSERT_EQUAL_STRING("", command.ssid);

  const uint8_t unknown[] = { 0x07, 0x00 };
  TEST_ASSERT_TRUE(improvParseCommand(unknown, sizeof(unknown), &command));
  TEST_ASSERT_EQUAL_HEX8(0x07, command.id);
}

void test_open_network_and_longest_login_parse() {
  ImprovCommand command;
  const uint8_t open[] = { IMPROV_WIFI_SETTINGS, 0x06, 0x04, 'C', 'a', 'f', 'e', 0x00 };
  TEST_ASSERT_TRUE(improvParseCommand(open, sizeof(open), &command));
  TEST_ASSERT_EQUAL_STRING("Cafe", command.ssid);
  TEST_ASSERT_EQUAL_STRING("", command.password);

  uint8_t longest[2 + 1 + 32 + 1 + 64];
  longest[0] = IMPROV_WIFI_SETTINGS;
  longest[1] = sizeof(longest) - 2;
  longest[2] = 32;
  memset(longest + 3, 'n', 32);
  longest[35] = 64;
  memset(longest + 36, 'p', 64);
  TEST_ASSERT_TRUE(improvParseCommand(longest, sizeof(longest), &command));
  TEST_ASSERT_EQUAL(32, strlen(command.ssid));
  TEST_ASSERT_EQUAL(64, strlen(command.password));
}

void test_broken_commands_are_refused() {
  ImprovCommand command;
  const uint8_t tooShort[] = { IMPROV_GET_STATE };
  TEST_ASSERT_FALSE(improvParseCommand(tooShort, sizeof(tooShort), &command));

  const uint8_t wrongLength[] = { IMPROV_GET_STATE, 0x01 };
  TEST_ASSERT_FALSE(improvParseCommand(wrongLength, sizeof(wrongLength), &command));

  const uint8_t emptyName[] = { IMPROV_WIFI_SETTINGS, 0x02, 0x00, 0x00 };
  TEST_ASSERT_FALSE(improvParseCommand(emptyName, sizeof(emptyName), &command));

  const uint8_t nameRunsPast[] = { IMPROV_WIFI_SETTINGS, 0x03, 0x05, 'a', 'b' };
  TEST_ASSERT_FALSE(improvParseCommand(nameRunsPast, sizeof(nameRunsPast), &command));

  const uint8_t noPassword[] = { IMPROV_WIFI_SETTINGS, 0x02, 0x01, 'a' };
  TEST_ASSERT_FALSE(improvParseCommand(noPassword, sizeof(noPassword), &command));

  const uint8_t byteLeftOver[] = { IMPROV_WIFI_SETTINGS, 0x04, 0x01, 'a', 0x00, 'x' };
  TEST_ASSERT_FALSE(improvParseCommand(byteLeftOver, sizeof(byteLeftOver), &command));

  const uint8_t zeroInName[] = { IMPROV_WIFI_SETTINGS, 0x04, 0x02, 'a', 0x00, 0x00 };
  TEST_ASSERT_FALSE(improvParseCommand(zeroInName, sizeof(zeroInName), &command));

  uint8_t longName[2 + 1 + 33 + 1];
  longName[0] = IMPROV_WIFI_SETTINGS;
  longName[1] = sizeof(longName) - 2;
  longName[2] = 33;
  memset(longName + 3, 'n', 33);
  longName[36] = 0;
  TEST_ASSERT_FALSE(improvParseCommand(longName, sizeof(longName), &command));

  uint8_t longPassword[2 + 2 + 1 + 65];
  longPassword[0] = IMPROV_WIFI_SETTINGS;
  longPassword[1] = sizeof(longPassword) - 2;
  longPassword[2] = 1;
  longPassword[3] = 'n';
  longPassword[4] = 65;
  memset(longPassword + 5, 'p', 65);
  TEST_ASSERT_FALSE(improvParseCommand(longPassword, sizeof(longPassword), &command));
}

// Runs the watch in 100 ms steps. @return the first result that is not WAIT, and its time
static ImprovJoin watchUntil(ImprovJoinWatch& watch, uint32_t from, uint32_t to, bool pending, bool online,
                             uint32_t* at) {
  for (uint32_t t = from; t - from <= to - from; t += 100) {
    ImprovJoin result = watch.update(t, pending, online);
    if (result != IMPROV_JOIN_WAIT) {
      *at = t;
      return result;
    }
  }
  return IMPROV_JOIN_WAIT;
}

void test_old_network_does_not_count_as_joined() {
  ImprovJoinWatch watch;
  uint32_t at = 0;
  watch.start(0);
  TEST_ASSERT_EQUAL(IMPROV_JOIN_WAIT, watchUntil(watch, 0, 900, true, true, &at));  // not in use yet
  // In use at 1000. The board still shows online for a moment.
  TEST_ASSERT_EQUAL(IMPROV_JOIN_WAIT, watchUntil(watch, 1000, 1900, false, true, &at));
  TEST_ASSERT_EQUAL(IMPROV_JOIN_WAIT, watchUntil(watch, 2000, 4000, false, false, &at));
  TEST_ASSERT_EQUAL(IMPROV_JOIN_DONE, watchUntil(watch, 4100, 5000, false, true, &at));
  TEST_ASSERT_EQUAL(4100, at);
}

void test_quick_join_counts_after_the_settle_time() {
  ImprovJoinWatch watch;
  uint32_t at = 0;
  watch.start(5000);
  watch.update(5000, true, false);
  TEST_ASSERT_EQUAL(IMPROV_JOIN_DONE, watchUntil(watch, 6000, 9000, false, true, &at));
  TEST_ASSERT_EQUAL(6000 + IMPROV_SETTLE_MS, at);
}

void test_no_join_fails_at_the_limit() {
  ImprovJoinWatch watch;
  uint32_t at = 0;
  uint32_t start = 0xFFFFF000UL;  // across the millis wrap
  watch.start(start);
  TEST_ASSERT_EQUAL(IMPROV_JOIN_FAILED, watchUntil(watch, start, start + 40000, false, false, &at));
  TEST_ASSERT_EQUAL(start + IMPROV_JOIN_LIMIT_MS, at);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_reads_the_spec_example);
  RUN_TEST(test_wrong_checksum_is_reported);
  RUN_TEST(test_test_commands_are_not_taken);
  RUN_TEST(test_other_version_is_dropped_and_the_next_frame_read);
  RUN_TEST(test_longer_data_than_the_buffer_is_dropped);
  RUN_TEST(test_an_i_inside_a_broken_header_starts_again);
  RUN_TEST(test_a_frame_that_stops_is_dropped);
  RUN_TEST(test_reads_a_frame_across_the_millis_wrap);
  RUN_TEST(test_builds_a_state_frame);
  RUN_TEST(test_builds_the_device_info_result);
  RUN_TEST(test_result_that_does_not_fit_is_refused);
  RUN_TEST(test_a_built_frame_reads_back);
  RUN_TEST(test_other_commands_parse_without_a_login);
  RUN_TEST(test_open_network_and_longest_login_parse);
  RUN_TEST(test_broken_commands_are_refused);
  RUN_TEST(test_old_network_does_not_count_as_joined);
  RUN_TEST(test_quick_join_counts_after_the_settle_time);
  RUN_TEST(test_no_join_fails_at_the_limit);
  return UNITY_END();
}
