// Unit tests for the sounds in lib/ClockLogic/Sound. They run on the PC: pio test -e native

#include <unity.h>

#include "Sound.h"

void setUp() {}
void tearDown() {}

// Runs the player in 1 ms steps from fromMs to toMs and checks the tone at the end
static void runSound(SoundPlayer& player, uint32_t fromMs, uint32_t toMs) {
  for (uint32_t ms = fromMs; ms <= toMs; ms++) player.update(ms);
}

static void test_sound_beep_plays_once() {
  SoundPlayer player;
  TEST_ASSERT_FALSE(player.update(0));
  player.play(SOUND_BEEP, 0);
  TEST_ASSERT_TRUE(player.update(0));
  TEST_ASSERT_EQUAL_UINT16(3000, player.frequency());
  TEST_ASSERT_FALSE(player.update(59));
  TEST_ASSERT_TRUE(player.update(60));
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, player.sound());
}

static void test_sound_chime_and_double_beep() {
  SoundPlayer player;
  player.play(SOUND_CHIME, 0);
  runSound(player, 0, 299);
  TEST_ASSERT_EQUAL_UINT16(1568, player.frequency());
  runSound(player, 300, 799);
  TEST_ASSERT_EQUAL_UINT16(1319, player.frequency());
  runSound(player, 800, 800);
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());

  player.play(SOUND_DOUBLE_BEEP, 1000);
  runSound(player, 1000, 1059);
  TEST_ASSERT_EQUAL_UINT16(3000, player.frequency());
  runSound(player, 1060, 1139);
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  runSound(player, 1140, 1199);
  TEST_ASSERT_EQUAL_UINT16(3000, player.frequency());
  runSound(player, 1200, 1200);
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, player.sound());
}

static void test_sound_alarm_repeats_until_stopped() {
  SoundPlayer player;
  player.play(SOUND_ALARM, 0);
  runSound(player, 0, 1299);   // 4 beeps and the pause take 1300 ms
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  runSound(player, 1300, 1300);
  TEST_ASSERT_EQUAL_UINT16(2700, player.frequency());   // again from the start
  TEST_ASSERT_EQUAL_UINT8(SOUND_ALARM, player.sound());
  player.stop();
  TEST_ASSERT_TRUE(player.update(1301));
  TEST_ASSERT_EQUAL_UINT16(0, player.frequency());
  TEST_ASSERT_EQUAL_UINT8(SOUND_NONE, player.sound());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sound_beep_plays_once);
  RUN_TEST(test_sound_chime_and_double_beep);
  RUN_TEST(test_sound_alarm_repeats_until_stopped);
  return UNITY_END();
}
