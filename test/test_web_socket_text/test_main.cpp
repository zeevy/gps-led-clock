// Unit tests for the WebSocket parts in lib/WifiLogic/WebSocketText. They run on the PC: pio test -e native

#include <stdint.h>
#include <unity.h>

#include "WebSocketText.h"

void setUp() {}
void tearDown() {}

static void test_websocket_accept_key_from_rfc_6455() {
  char input[WS_HASH_INPUT_LENGTH + 1];
  TEST_ASSERT_TRUE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ==", input, sizeof(input)));
  TEST_ASSERT_EQUAL_STRING("dGhlIHNhbXBsZSBub25jZQ==258EAFA5-E914-47DA-95CA-C5AB0DC85B11", input);
  // The SHA-1 of that text, from RFC 6455 section 1.3
  const uint8_t digest[WS_DIGEST_LENGTH] = { 0xb3, 0x7a, 0x4f, 0x2c, 0xc0, 0x62, 0x4f, 0x16, 0x90, 0xf6,
                                             0x46, 0x06, 0xcf, 0x38, 0x59, 0x45, 0xb2, 0xbe, 0xc4, 0xea };
  char accept[WS_ACCEPT_LENGTH + 1];
  wsAcceptKey(digest, accept);
  TEST_ASSERT_EQUAL_STRING("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", accept);

  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ=", input, sizeof(input)));   // too short
  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ.=", input, sizeof(input)));  // no padding
  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbX*sZSBub25jZQ==", input, sizeof(input)));  // not base 64
  TEST_ASSERT_FALSE(wsHashInput("dGhlIHNhbXBsZSBub25jZQ==", input, sizeof(input) - 1));
  TEST_ASSERT_FALSE(wsHashInput(nullptr, input, sizeof(input)));
}

static void test_websocket_frames() {
  uint8_t head[WS_HEADER_MAX];
  TEST_ASSERT_EQUAL_UINT32(2, wsTextHeader(125, head));
  TEST_ASSERT_EQUAL_HEX8(0x81, head[0]);
  TEST_ASSERT_EQUAL_HEX8(125, head[1]);
  TEST_ASSERT_EQUAL_UINT32(4, wsTextHeader(600, head));
  TEST_ASSERT_EQUAL_HEX8(126, head[1]);
  TEST_ASSERT_EQUAL_HEX8(0x02, head[2]);
  TEST_ASSERT_EQUAL_HEX8(0x58, head[3]);
  TEST_ASSERT_EQUAL_UINT32(0, wsTextHeader(65536, head));

  const uint8_t close[] = { 0x88, 0x80 };
  const uint8_t text[] = { 0x81, 0x80 };
  TEST_ASSERT_TRUE(wsIsClose(close, sizeof(close)));
  TEST_ASSERT_FALSE(wsIsClose(text, sizeof(text)));
  TEST_ASSERT_FALSE(wsIsClose(close, 0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_websocket_accept_key_from_rfc_6455);
  RUN_TEST(test_websocket_frames);
  return UNITY_END();
}
