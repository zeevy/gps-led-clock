// Unit tests for lib/WifiLogic/SaveTimer: when a page change, a Home Assistant change and a
// failed write are saved. They run on the PC: pio test -e native

#include <unity.h>

#include "SaveTimer.h"

void setUp() {}
void tearDown() {}

static const uint32_t MINUTE = 60000UL;

static void test_nothing_waits_at_the_start() {
  SaveTimer saves;
  TEST_ASSERT_FALSE(saves.waiting());
  TEST_ASSERT_FALSE(saves.due(0));
  TEST_ASSERT_FALSE(saves.due(100 * MINUTE));
  TEST_ASSERT_FALSE(saves.failing());
  TEST_ASSERT_EQUAL_UINT16(0, saves.failures());
}

static void test_page_change_saves_3_s_after_the_last() {
  SaveTimer saves;
  saves.changed(1000);
  saves.changed(2500);  // a burst: the time moves with each change
  TEST_ASSERT_TRUE(saves.waiting());
  TEST_ASSERT_FALSE(saves.due(2500 + SAVE_AFTER_MS - 1));
  TEST_ASSERT_TRUE(saves.due(2500 + SAVE_AFTER_MS));
  saves.saved(true, 2500 + SAVE_AFTER_MS);
  TEST_ASSERT_FALSE(saves.waiting());
  TEST_ASSERT_FALSE(saves.due(10 * MINUTE));
}

static void test_ha_change_saves_30_min_after_the_first() {
  SaveTimer saves;
  saves.changedByHa(5000);
  saves.changedByHa(5000 + 10 * MINUTE);  // a later one keeps the first time
  saves.changedByHa(5000 + 29 * MINUTE);
  TEST_ASSERT_FALSE(saves.due(5000 + SAVE_HA_AFTER_MS - 1));
  TEST_ASSERT_TRUE(saves.due(5000 + SAVE_HA_AFTER_MS));
}

static void test_page_change_saves_a_waiting_ha_change_sooner() {
  SaveTimer saves;
  saves.changedByHa(5000);
  saves.changed(6000);
  TEST_ASSERT_TRUE(saves.due(6000 + SAVE_AFTER_MS));
}

static void test_ha_change_keeps_a_waiting_page_time() {
  SaveTimer saves;
  saves.changed(6000);
  saves.changedByHa(7000);
  TEST_ASSERT_TRUE(saves.due(6000 + SAVE_AFTER_MS));
}

static void test_ha_change_after_a_save_waits_30_min_again() {
  SaveTimer saves;
  saves.changed(1000);
  saves.saved(true, 1000 + SAVE_AFTER_MS);
  saves.changedByHa(20000);
  TEST_ASSERT_FALSE(saves.due(20000 + SAVE_AFTER_MS));
  TEST_ASSERT_TRUE(saves.due(20000 + SAVE_HA_AFTER_MS));
}

static void test_failed_write_tries_again_a_minute_later() {
  SaveTimer saves;
  saves.changed(1000);
  uint32_t failedAt = 1000 + SAVE_AFTER_MS;
  saves.saved(false, failedAt);
  TEST_ASSERT_TRUE(saves.failing());
  TEST_ASSERT_EQUAL_UINT16(1, saves.failures());
  TEST_ASSERT_TRUE(saves.waiting());
  TEST_ASSERT_FALSE(saves.due(failedAt + SAVE_RETRY_MS - 1));
  TEST_ASSERT_TRUE(saves.due(failedAt + SAVE_RETRY_MS));

  saves.saved(false, failedAt + SAVE_RETRY_MS);
  TEST_ASSERT_EQUAL_UINT16(2, saves.failures());
  saves.saved(true, failedAt + 2 * SAVE_RETRY_MS);
  TEST_ASSERT_FALSE(saves.failing());
  TEST_ASSERT_FALSE(saves.waiting());
  TEST_ASSERT_EQUAL_UINT16(2, saves.failures());  // the count stays for the System screen
}

static void test_failed_ha_save_also_tries_again_a_minute_later() {
  SaveTimer saves;
  saves.changedByHa(0);
  saves.saved(false, SAVE_HA_AFTER_MS);
  saves.changedByHa(SAVE_HA_AFTER_MS + 1000);  // waits already: the retry time stays
  TEST_ASSERT_TRUE(saves.due(SAVE_HA_AFTER_MS + SAVE_RETRY_MS));
}

static void test_failure_count_stops_at_its_top() {
  SaveTimer saves;
  for (uint32_t i = 0; i < 70000UL; i++) saves.saved(false, i);
  TEST_ASSERT_EQUAL_UINT16(UINT16_MAX, saves.failures());
}

static void test_times_across_the_millis_wrap() {
  SaveTimer saves;
  const uint32_t nearWrap = 0xFFFFFFFFUL - 1000;
  saves.changed(nearWrap);
  TEST_ASSERT_FALSE(saves.due(nearWrap + 1000));  // 0xFFFFFFFF, 2 s early
  TEST_ASSERT_FALSE(saves.due(1000));             // after the wrap, 999 ms early
  TEST_ASSERT_TRUE(saves.due(1999));              // the wrap plus 2 s
  saves.saved(true, 1999);
  saves.changedByHa(nearWrap);
  TEST_ASSERT_FALSE(saves.due(SAVE_HA_AFTER_MS - 1002));
  TEST_ASSERT_TRUE(saves.due(SAVE_HA_AFTER_MS - 1001));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_waits_at_the_start);
  RUN_TEST(test_page_change_saves_3_s_after_the_last);
  RUN_TEST(test_ha_change_saves_30_min_after_the_first);
  RUN_TEST(test_page_change_saves_a_waiting_ha_change_sooner);
  RUN_TEST(test_ha_change_keeps_a_waiting_page_time);
  RUN_TEST(test_ha_change_after_a_save_waits_30_min_again);
  RUN_TEST(test_failed_write_tries_again_a_minute_later);
  RUN_TEST(test_failed_ha_save_also_tries_again_a_minute_later);
  RUN_TEST(test_failure_count_stops_at_its_top);
  RUN_TEST(test_times_across_the_millis_wrap);
  return UNITY_END();
}
