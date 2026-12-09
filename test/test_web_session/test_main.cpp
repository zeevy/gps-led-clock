// Unit tests for the web UI sessions in lib/WifiLogic/WebSession: the 30 minutes, the 4
// slots and the cookie. They run on the PC: pio test -e native

#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "WebSession.h"

void setUp() {}
void tearDown() {}

static const uint32_t MINUTE = 60000UL;

/** Opens a session made from one number and gives back its token */
static void openWith(WebSessions& sessions, uint32_t seed, uint32_t nowMs, char* token) {
  const uint32_t random[4] = { seed, seed + 1, seed + 2, seed + 3 };
  char cookie[WEB_SESSION_COOKIE_SIZE];
  sessions.open(random, nowMs, cookie, sizeof(cookie));
  // "gcsid=" then the 32 hex digits
  memcpy(token, cookie + 6, WEB_SESSION_TOKEN_LENGTH);
  token[WEB_SESSION_TOKEN_LENGTH] = '\0';
}

static bool in(WebSessions& sessions, const char* token, uint32_t nowMs) {
  char header[64];
  snprintf(header, sizeof(header), "gcsid=%s", token);
  return sessions.isIn(header, nowMs);
}

static void test_cookie_text_and_token() {
  WebSessions sessions;
  const uint32_t random[4] = { 0x0123abcdUL, 0x1UL, 0xffffffffUL, 0x0UL };
  char cookie[WEB_SESSION_COOKIE_SIZE];
  sessions.open(random, 1000, cookie, sizeof(cookie));
  TEST_ASSERT_EQUAL_STRING(
      "gcsid=0123abcd00000001ffffffff00000000; Path=/; Max-Age=1800; HttpOnly; SameSite=Strict", cookie);
  TEST_ASSERT_EQUAL_STRING("gcsid=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict", flashAddress(webSessionEndCookie()));
}

static void test_signed_in_for_30_minutes() {
  WebSessions sessions;
  char token[33];
  TEST_ASSERT_FALSE(sessions.anyOpen(0));
  openWith(sessions, 7, 5000, token);
  TEST_ASSERT_TRUE(sessions.anyOpen(5000));
  TEST_ASSERT_TRUE(in(sessions, token, 5000));
  TEST_ASSERT_TRUE(in(sessions, token, 5000 + 30 * MINUTE - 1));
  TEST_ASSERT_FALSE(in(sessions, token, 5000 + 30 * MINUTE));
  TEST_ASSERT_FALSE(sessions.anyOpen(5000));  // it ran out and its slot is free again
}

static void test_session_across_the_millis_wrap() {
  WebSessions sessions;
  char token[33];
  uint32_t start = 0xFFFFFFFFUL - MINUTE;
  openWith(sessions, 7, start, token);
  TEST_ASSERT_TRUE(in(sessions, token, start + 29 * MINUTE));  // after the wrap
  TEST_ASSERT_FALSE(in(sessions, token, start + 30 * MINUTE));
}

static void test_four_browsers_and_a_fifth_ends_the_oldest() {
  WebSessions sessions;
  char tokens[5][33];
  // The second slot gets the oldest sign in, so the first slot is not simply taken
  const uint32_t startMinutes[4] = { 3, 0, 1, 2 };
  for (uint8_t i = 0; i < 4; i++) openWith(sessions, 100 * i, startMinutes[i] * MINUTE, tokens[i]);
  for (uint8_t i = 0; i < 4; i++) TEST_ASSERT_TRUE(in(sessions, tokens[i], 4 * MINUTE));
  openWith(sessions, 400, 5 * MINUTE, tokens[4]);
  TEST_ASSERT_FALSE(in(sessions, tokens[1], 5 * MINUTE));
  TEST_ASSERT_TRUE(in(sessions, tokens[0], 5 * MINUTE));
  for (uint8_t i = 2; i < 5; i++) TEST_ASSERT_TRUE(in(sessions, tokens[i], 5 * MINUTE));
}

static void test_a_free_slot_comes_before_the_oldest() {
  WebSessions sessions;
  char first[33], second[33], third[33];
  openWith(sessions, 1, 0, first);
  openWith(sessions, 2, MINUTE, second);
  openWith(sessions, 3, 2 * MINUTE, third);
  TEST_ASSERT_TRUE(in(sessions, first, 2 * MINUTE));  // two slots were still free
  TEST_ASSERT_TRUE(in(sessions, second, 2 * MINUTE));
}

static void test_cookie_forms() {
  WebSessions sessions;
  char token[33];
  openWith(sessions, 9, 0, token);
  char header[128];
  snprintf(header, sizeof(header), "theme=dark; gcsid=%s", token);
  TEST_ASSERT_TRUE(sessions.isIn(header, 0));
  snprintf(header, sizeof(header), "gcsid=%s; theme=dark", token);
  TEST_ASSERT_TRUE(sessions.isIn(header, 0));
  snprintf(header, sizeof(header), "a=1; gcsid=%s; b=2", token);
  TEST_ASSERT_TRUE(sessions.isIn(header, 0));
}

static void test_bad_cookies_are_not_signed_in() {
  WebSessions sessions;
  char token[33];
  openWith(sessions, 9, 0, token);
  char header[128];
  TEST_ASSERT_FALSE(sessions.isIn(nullptr, 0));  // no Cookie header
  TEST_ASSERT_FALSE(sessions.isIn("", 0));
  TEST_ASSERT_FALSE(sessions.isIn("theme=dark", 0));
  snprintf(header, sizeof(header), "xgcsid=%s", token);  // another cookie that ends in our name
  TEST_ASSERT_FALSE(sessions.isIn(header, 0));
  snprintf(header, sizeof(header), "a=1;gcsid=%s", token);  // no space after the ;
  TEST_ASSERT_FALSE(sessions.isIn(header, 0));
  snprintf(header, sizeof(header), "; gcsid=%s", token);  // starts with "; ", as before
  TEST_ASSERT_FALSE(sessions.isIn(header, 0));
  snprintf(header, sizeof(header), "gcsid=%.31s", token);  // one digit short
  TEST_ASSERT_FALSE(sessions.isIn(header, 0));
  snprintf(header, sizeof(header), "gcsid=%s0", token);  // one digit too many
  TEST_ASSERT_FALSE(sessions.isIn(header, 0));
  snprintf(header, sizeof(header), "gcsid=%.31s%c", token, token[31] == '0' ? '1' : '0');  // last digit wrong
  TEST_ASSERT_FALSE(sessions.isIn(header, 0));
  TEST_ASSERT_FALSE(sessions.isIn("gcsid=", 0));
  // The first gcsid counts, as before
  snprintf(header, sizeof(header), "gcsid=00000000000000000000000000000000; gcsid=%s", token);
  TEST_ASSERT_FALSE(sessions.isIn(header, 0));
}

static void test_no_session_and_empty_slots_never_match() {
  WebSessions sessions;
  TEST_ASSERT_FALSE(sessions.isIn("gcsid=00000000000000000000000000000000", 0));
  char token[33];
  openWith(sessions, 9, 0, token);
  // The three free slots hold empty tokens, which must not match anything
  TEST_ASSERT_FALSE(sessions.isIn("gcsid=00000000000000000000000000000000", 0));
}

static void test_new_pin_ends_every_session() {
  WebSessions sessions;
  char first[33], second[33];
  openWith(sessions, 1, 0, first);
  openWith(sessions, 2, 0, second);
  sessions.endAll();
  TEST_ASSERT_FALSE(sessions.anyOpen(0));
  TEST_ASSERT_FALSE(in(sessions, first, 0));
  TEST_ASSERT_FALSE(in(sessions, second, 0));
}

static void test_sign_out_ends_only_that_session() {
  WebSessions sessions;
  char first[33], second[33];
  openWith(sessions, 1, 0, first);
  openWith(sessions, 5, 0, second);
  char header[80];
  snprintf(header, sizeof(header), "theme=dark; gcsid=%s", first);
  sessions.end(header, 1000);
  TEST_ASSERT_FALSE(in(sessions, first, 1000));
  TEST_ASSERT_TRUE(in(sessions, second, 1000));  // the other browser stays signed in
  sessions.end(header, 1000);                    // signed out already: nothing happens
  sessions.end(nullptr, 1000);                   // no cookie at all
  sessions.end("gcsid=00000000000000000000000000000000", 1000);
  TEST_ASSERT_TRUE(in(sessions, second, 1000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_cookie_text_and_token);
  RUN_TEST(test_signed_in_for_30_minutes);
  RUN_TEST(test_session_across_the_millis_wrap);
  RUN_TEST(test_four_browsers_and_a_fifth_ends_the_oldest);
  RUN_TEST(test_a_free_slot_comes_before_the_oldest);
  RUN_TEST(test_cookie_forms);
  RUN_TEST(test_bad_cookies_are_not_signed_in);
  RUN_TEST(test_no_session_and_empty_slots_never_match);
  RUN_TEST(test_new_pin_ends_every_session);
  RUN_TEST(test_sign_out_ends_only_that_session);
  return UNITY_END();
}
