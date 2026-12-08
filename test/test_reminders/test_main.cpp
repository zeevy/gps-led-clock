// Unit tests for the reminders and countdowns in lib/ClockLogic.
// They run on the PC: pio test -e native
// 2026-12-07 is a Monday. 2028 is a leap year, 2027 is not.

#include <string.h>
#include <unity.h>

#include "ClockLogic.h"
#include "Reminders.h"

void setUp() {}
void tearDown() {}

static const uint32_t MISSED_SECONDS = 15 * 60UL;

static uint16_t dayOf(uint16_t year, uint8_t month, uint8_t day) {
  return secondsSince2000(year, month, day, 0, 0, 0) / 86400UL;
}

// Local time in seconds from 2000-01-01
static uint32_t at(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second) {
  return secondsSince2000(year, month, day, hour, minute, second);
}

static bool fallsOn(const Reminder& reminder, uint16_t day) {
  return nextReminderDay(reminder, day) == day;
}

// ---------------------------------------------------------------------------
// Repeats
// ---------------------------------------------------------------------------

static void test_weekdays_and_every_day() {
  Reminder gym = { MONDAY | THURSDAY, 0, 0, 0, 18, 0, 0, "GYM" };
  TEST_ASSERT_TRUE(fallsOn(gym, dayOf(2026, 12, 7)));    // Monday
  TEST_ASSERT_FALSE(fallsOn(gym, dayOf(2026, 12, 8)));   // Tuesday
  TEST_ASSERT_TRUE(fallsOn(gym, dayOf(2026, 12, 10)));   // Thursday
  TEST_ASSERT_EQUAL_UINT16(dayOf(2026, 12, 10), nextReminderDay(gym, dayOf(2026, 12, 8)));

  Reminder tablets = { EVERY_DAY, 0, 0, 0, 21, 0, 0, "TABLETS" };
  for (uint16_t day = dayOf(2026, 12, 1); day <= dayOf(2026, 12, 14); day++) {
    TEST_ASSERT_TRUE(fallsOn(tablets, day));
  }

  Reminder noDay = { 0, 0, 0, 0, 21, 0, 0, "NO DAY" };
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, nextReminderDay(noDay, dayOf(2026, 12, 7)));
}

static void test_once_on_its_date_only() {
  Reminder dentist = { ONCE, 2027, 15, 3, 16, 30, 0, "DENTIST" };
  TEST_ASSERT_TRUE(fallsOn(dentist, dayOf(2027, 3, 15)));
  TEST_ASSERT_FALSE(fallsOn(dentist, dayOf(2027, 3, 14)));
  TEST_ASSERT_FALSE(fallsOn(dentist, dayOf(2028, 3, 15)));
  TEST_ASSERT_EQUAL_UINT16(dayOf(2027, 3, 15), nextReminderDay(dentist, dayOf(2026, 12, 7)));
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, nextReminderDay(dentist, dayOf(2027, 3, 16)));  // passed
}

static void test_monthly_day_31_falls_on_the_last_day_of_a_shorter_month() {
  Reminder rent = { MONTHLY, 0, 31, 0, 10, 0, 0, "PAY THE RENT" };
  TEST_ASSERT_TRUE(fallsOn(rent, dayOf(2027, 1, 31)));
  TEST_ASSERT_TRUE(fallsOn(rent, dayOf(2027, 2, 28)));
  TEST_ASSERT_TRUE(fallsOn(rent, dayOf(2028, 2, 29)));
  TEST_ASSERT_FALSE(fallsOn(rent, dayOf(2028, 2, 28)));
  TEST_ASSERT_TRUE(fallsOn(rent, dayOf(2027, 4, 30)));
  TEST_ASSERT_FALSE(fallsOn(rent, dayOf(2027, 3, 30)));

  // After this month's day it is next month's, also over the new year
  Reminder bills = { MONTHLY, 0, 1, 0, 9, 0, 0, "BILLS" };
  TEST_ASSERT_EQUAL_UINT16(dayOf(2027, 1, 1), nextReminderDay(bills, dayOf(2026, 12, 2)));
  TEST_ASSERT_EQUAL_UINT16(dayOf(2026, 12, 1), nextReminderDay(bills, dayOf(2026, 11, 30)));
}

static void test_yearly_and_29_february() {
  Reminder christmas = { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" };
  TEST_ASSERT_TRUE(fallsOn(christmas, dayOf(2026, 12, 25)));
  TEST_ASSERT_FALSE(fallsOn(christmas, dayOf(2026, 12, 24)));
  TEST_ASSERT_EQUAL_UINT16(dayOf(2027, 12, 25), nextReminderDay(christmas, dayOf(2026, 12, 26)));

  Reminder birthday = { YEARLY, 0, 29, 2, 8, 0, 0, "BIRTHDAY" };
  TEST_ASSERT_TRUE(fallsOn(birthday, dayOf(2028, 2, 29)));
  TEST_ASSERT_FALSE(fallsOn(birthday, dayOf(2028, 2, 28)));
  TEST_ASSERT_TRUE(fallsOn(birthday, dayOf(2027, 2, 28)));
  TEST_ASSERT_FALSE(fallsOn(birthday, dayOf(2027, 3, 1)));
}

static void test_valid_reminder() {
  TEST_ASSERT_TRUE(validReminder({ ONCE, 2028, 29, 2, 9, 0, 0, "LEAP DAY" }));
  TEST_ASSERT_FALSE(validReminder({ ONCE, 2027, 29, 2, 9, 0, 0, "X" }));
  TEST_ASSERT_TRUE(validReminder({ ONCE, 2135, 31, 12, 23, 59, 255, "LAST" }));
  TEST_ASSERT_FALSE(validReminder({ ONCE, 2023, 31, 12, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ ONCE, 2136, 1, 1, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ ONCE, 2027, 1, 13, 9, 0, 0, "X" }));
  TEST_ASSERT_TRUE(validReminder({ YEARLY, 0, 29, 2, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ YEARLY, 0, 30, 2, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ YEARLY, 0, 31, 4, 9, 0, 0, "X" }));
  TEST_ASSERT_TRUE(validReminder({ MONTHLY, 0, 31, 0, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ MONTHLY, 0, 0, 0, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ MONTHLY, 0, 32, 0, 9, 0, 0, "X" }));
  TEST_ASSERT_TRUE(validReminder({ EVERY_DAY, 0, 0, 0, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ 0, 0, 0, 0, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ YEARLY + 1, 0, 1, 1, 9, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ EVERY_DAY, 0, 0, 0, 24, 0, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ EVERY_DAY, 0, 0, 0, 9, 60, 0, "X" }));
  TEST_ASSERT_FALSE(validReminder({ EVERY_DAY, 0, 0, 0, 9, 0, 0, "" }));

  Reminder full = { EVERY_DAY, 0, 0, 0, 9, 0, 0, "" };
  memset(full.text, 'A', REMINDER_TEXT_SIZE - 1);
  TEST_ASSERT_TRUE(validReminder(full));  // 32 characters
  full.text[REMINDER_TEXT_SIZE - 1] = 'A';
  TEST_ASSERT_FALSE(validReminder(full));  // no end mark
}

static void test_bad_settings_never_fall() {
  uint16_t today = dayOf(2026, 12, 7);
  Reminder month13 = { YEARLY, 0, 1, 13, 9, 0, 0, "X" };
  Reminder day0 = { MONTHLY, 0, 0, 0, 9, 0, 0, "X" };
  Reminder day32 = { MONTHLY, 0, 32, 0, 9, 0, 0, "X" };
  Reminder year1999 = { ONCE, 1999, 1, 1, 9, 0, 0, "X" };
  Reminder unknownRepeat = { YEARLY + 1, 0, 1, 1, 9, 0, 0, "X" };
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, nextReminderDay(month13, today));
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, nextReminderDay(day0, today));
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, nextReminderDay(day32, today));
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, nextReminderDay(year1999, today));
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, nextReminderDay(unknownRepeat, today));
}

// ---------------------------------------------------------------------------
// Countdown
// ---------------------------------------------------------------------------

static void test_countdown_days() {
  Reminder christmas = { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" };
  TEST_ASSERT_EQUAL_UINT8(0, daysToReminder(christmas, dayOf(2026, 12, 14)));   // 11 days: not yet
  TEST_ASSERT_EQUAL_UINT8(10, daysToReminder(christmas, dayOf(2026, 12, 15)));
  TEST_ASSERT_EQUAL_UINT8(1, daysToReminder(christmas, dayOf(2026, 12, 24)));
  TEST_ASSERT_EQUAL_UINT8(0, daysToReminder(christmas, dayOf(2026, 12, 25)));   // the day itself
  TEST_ASSERT_EQUAL_UINT8(0, daysToReminder(christmas, dayOf(2026, 12, 26)));

  Reminder officeOpens = { YEARLY, 0, 2, 1, 9, 0, 5, "OFFICE OPENS" };
  TEST_ASSERT_EQUAL_UINT8(3, daysToReminder(officeOpens, dayOf(2026, 12, 30)));  // over the new year

  Reminder rent = { MONTHLY, 0, 31, 0, 10, 0, 3, "PAY THE RENT" };
  TEST_ASSERT_EQUAL_UINT8(2, daysToReminder(rent, dayOf(2027, 2, 26)));  // on 28 February

  Reminder dentist = { ONCE, 2027, 15, 3, 9, 0, 255, "DENTIST" };
  TEST_ASSERT_EQUAL_UINT8(98, daysToReminder(dentist, dayOf(2026, 12, 7)));
  TEST_ASSERT_EQUAL_UINT8(0, daysToReminder(dentist, dayOf(2027, 3, 20)));  // passed

  Reminder noCountdown = { YEARLY, 0, 25, 12, 9, 0, 0, "CHRISTMAS" };
  TEST_ASSERT_EQUAL_UINT8(0, daysToReminder(noCountdown, dayOf(2026, 12, 24)));
}

// ---------------------------------------------------------------------------
// When a reminder beeps and shows
// ---------------------------------------------------------------------------

static const Reminder TABLETS_AT_9[] = { { EVERY_DAY, 0, 0, 0, 9, 0, 0, "TABLETS" } };

static void test_beeps_at_its_time_and_shows_until_cleared() {
  uint16_t cleared[1] = { NO_DAY };
  Reminders reminders(TABLETS_AT_9, cleared, 1, MISSED_SECONDS);

  uint32_t t = at(2026, 12, 7, 8, 59, 59);
  TEST_ASSERT_FALSE(reminders.update(true, t));
  TEST_ASSERT_EQUAL_UINT8(0, reminders.showing());
  TEST_ASSERT_TRUE(reminders.update(true, t + 1));    // 09:00:00
  TEST_ASSERT_EQUAL_UINT8(1, reminders.showing());
  TEST_ASSERT_FALSE(reminders.update(true, t + 2));   // one beep only
  TEST_ASSERT_EQUAL_UINT8(1, reminders.showing());

  TEST_ASSERT_TRUE(reminders.clear());
  TEST_ASSERT_EQUAL_UINT16(dayOf(2026, 12, 7), cleared[0]);
  TEST_ASSERT_EQUAL_UINT8(0, reminders.showing());
  TEST_ASSERT_FALSE(reminders.update(true, t + 60));
  TEST_ASSERT_EQUAL_UINT8(0, reminders.showing());
  TEST_ASSERT_FALSE(reminders.clear());  // nothing showed

  // The next day it beeps again
  TEST_ASSERT_FALSE(reminders.update(true, at(2026, 12, 8, 8, 59, 59)));
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 8, 9, 0, 0)));
}

static void test_a_scroll_over_its_minute_still_beeps() {
  uint16_t cleared[1] = { NO_DAY };
  Reminders reminders(TABLETS_AT_9, cleared, 1, MISSED_SECONDS);
  reminders.update(true, at(2026, 12, 7, 8, 59, 50));
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 7, 9, 0, 12)));
}

static void test_shows_until_the_day_ends() {
  static const Reminder table[] = { { ONCE, 2026, 7, 12, 20, 0, 0, "PARTY" } };
  uint16_t cleared[1] = { NO_DAY };
  Reminders reminders(table, cleared, 1, MISSED_SECONDS);

  reminders.update(true, at(2026, 12, 7, 19, 59, 59));
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 7, 20, 0, 0)));
  reminders.update(true, at(2026, 12, 7, 23, 59, 59));
  TEST_ASSERT_EQUAL_UINT8(1, reminders.showing());
  reminders.update(true, at(2026, 12, 8, 0, 0, 0));
  TEST_ASSERT_EQUAL_UINT8(0, reminders.showing());
}

static void test_after_a_start_beeps_only_up_to_15_minutes_late() {
  uint16_t cleared[1] = { NO_DAY };
  Reminders late(TABLETS_AT_9, cleared, 1, MISSED_SECONDS);
  TEST_ASSERT_TRUE(late.update(true, at(2026, 12, 7, 9, 14, 59)));

  Reminders tooLate(TABLETS_AT_9, cleared, 1, MISSED_SECONDS);
  TEST_ASSERT_FALSE(tooLate.update(true, at(2026, 12, 7, 9, 15, 0)));
  TEST_ASSERT_EQUAL_UINT8(1, tooLate.showing());  // no beep, but it shows

  // A power cut after the press: cleared stays cleared
  cleared[0] = dayOf(2026, 12, 7);
  Reminders afterPress(TABLETS_AT_9, cleared, 1, MISSED_SECONDS);
  TEST_ASSERT_FALSE(afterPress.update(true, at(2026, 12, 7, 9, 5, 0)));
  TEST_ASSERT_EQUAL_UINT8(0, afterPress.showing());
}

static void test_lost_time_and_a_test_time() {
  uint16_t cleared[1] = { NO_DAY };
  Reminders reminders(TABLETS_AT_9, cleared, 1, MISSED_SECONDS);

  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 7, 9, 0, 0)));
  TEST_ASSERT_FALSE(reminders.update(false, 0));
  TEST_ASSERT_EQUAL_UINT8(0, reminders.showing());           // no time, nothing shows
  TEST_ASSERT_FALSE(reminders.update(true, at(2026, 12, 7, 9, 2, 0)));  // back: no second beep
  TEST_ASSERT_EQUAL_UINT8(1, reminders.showing());

  reminders.timeJumped();  // a test time from the serial monitor beeps it again
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 7, 9, 0, 5)));

  reminders.timeJumped();  // the test jumps past 09:15: no beep
  TEST_ASSERT_FALSE(reminders.update(true, at(2026, 12, 7, 11, 0, 0)));
}

static void test_clock_going_back_an_hour_does_not_beep_again() {
  static const Reminder table[] = { { EVERY_DAY, 0, 0, 0, 1, 30, 0, "TABLETS" } };
  uint16_t cleared[1] = { NO_DAY };
  Reminders reminders(table, cleared, 1, MISSED_SECONDS);

  reminders.update(true, at(2026, 10, 25, 1, 29, 59));
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 10, 25, 1, 30, 0)));
  reminders.update(true, at(2026, 10, 25, 1, 59, 59));
  reminders.update(true, at(2026, 10, 25, 1, 0, 0));
  reminders.update(true, at(2026, 10, 25, 1, 29, 59));
  TEST_ASSERT_FALSE(reminders.update(true, at(2026, 10, 25, 1, 30, 0)));
  TEST_ASSERT_EQUAL_UINT8(1, reminders.showing());
}

static void test_clear_leaves_later_reminders() {
  static const Reminder table[] = {
    { EVERY_DAY, 0, 0, 0, 9, 0, 0, "TABLETS" },
    { MONDAY, 0, 0, 0, 10, 0, 0, "CALL HOME" },
    { TUESDAY, 0, 0, 0, 9, 0, 0, "NOT TODAY" },
  };
  uint16_t cleared[3] = { NO_DAY, NO_DAY, NO_DAY };
  Reminders reminders(table, cleared, 3, MISSED_SECONDS);

  reminders.update(true, at(2026, 12, 7, 8, 59, 59));
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 7, 9, 0, 0)));
  TEST_ASSERT_EQUAL_UINT8(0x01, reminders.showing());
  TEST_ASSERT_TRUE(reminders.clear());
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, cleared[1]);

  reminders.update(true, at(2026, 12, 7, 9, 59, 59));
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 7, 10, 0, 0)));
  TEST_ASSERT_EQUAL_UINT8(0x02, reminders.showing());
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, cleared[2]);
}

// ---------------------------------------------------------------------------
// Reminder lists from the web UI
// ---------------------------------------------------------------------------

static void test_new_reminder_list_keeps_the_cleared_days() {
  Reminder before[] = {
    { EVERY_DAY, 0, 0, 0, 9, 0, 0, "TABLETS" },
    { MONDAY, 0, 0, 0, 10, 0, 0, "CALL HOME" },
  };
  uint16_t beforeDays[] = { 9837, 9830 };
  Reminder after[] = {
    { MONDAY, 0, 0, 0, 10, 0, 0, "CALL HOME" },
    { EVERY_DAY, 0, 0, 0, 9, 0, 0, "TABLETS!" },  // a new text is a change
    { EVERY_DAY, 0, 0, 0, 9, 0, 0, "TABLETS" },
    { EVERY_DAY, 0, 0, 0, 9, 0, 0, "TABLETS" },   // the same again gets no day
  };
  uint16_t afterDays[4];
  carryClearedDays(before, beforeDays, 2, after, afterDays, 4);
  TEST_ASSERT_EQUAL_UINT16(9830, afterDays[0]);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, afterDays[1]);
  TEST_ASSERT_EQUAL_UINT16(9837, afterDays[2]);
  TEST_ASSERT_EQUAL_UINT16(NO_DAY, afterDays[3]);
}

static void test_new_reminder_list_shows_without_a_second_beep() {
  static Reminder table[MAX_REMINDERS] = { { EVERY_DAY, 0, 0, 0, 9, 0, 0, "TABLETS" } };
  uint16_t cleared[MAX_REMINDERS];
  for (uint16_t& day : cleared) day = NO_DAY;
  Reminders reminders(table, cleared, 1, MISSED_SECONDS);
  reminders.update(true, at(2026, 12, 7, 8, 59, 59));
  TEST_ASSERT_TRUE(reminders.update(true, at(2026, 12, 7, 9, 0, 0)));
  TEST_ASSERT_EQUAL_UINT8(0x01, reminders.showing());

  // A new reminder for 08:00 comes first, so TABLETS moves to place 1
  Reminder next[] = { { EVERY_DAY, 0, 0, 0, 8, 0, 0, "WALK" }, table[0] };
  uint16_t days[2];
  carryClearedDays(table, cleared, 1, next, days, 2);
  for (uint8_t i = 0; i < 2; i++) {
    table[i] = next[i];
    cleared[i] = days[i];
  }
  reminders.setTable(table, 2);
  TEST_ASSERT_EQUAL_UINT8(0, reminders.showing());  // the old bits were for the old places

  // Both show; neither beeps, as WALK's time had passed when it was added
  TEST_ASSERT_FALSE(reminders.update(true, at(2026, 12, 7, 9, 0, 5)));
  TEST_ASSERT_EQUAL_UINT8(0x03, reminders.showing());
  TEST_ASSERT_TRUE(reminders.clear());
  TEST_ASSERT_EQUAL_UINT16(dayOf(2026, 12, 7), cleared[0]);
  TEST_ASSERT_EQUAL_UINT16(dayOf(2026, 12, 7), cleared[1]);
}

static void test_reminder_added_to_an_empty_list_after_its_time_does_not_beep() {
  static Reminder table[MAX_REMINDERS];
  uint16_t cleared[MAX_REMINDERS];
  for (uint16_t& day : cleared) day = NO_DAY;
  Reminders reminders(table, cleared, 0, MISSED_SECONDS);
  // src/Alerts.cpp runs update() on the Wi-Fi boards with an empty list too
  reminders.update(true, at(2026, 12, 7, 8, 0, 0));
  reminders.update(true, at(2026, 12, 7, 9, 35, 0));
  table[0] = { EVERY_DAY, 0, 0, 0, 9, 30, 0, "TABLETS" };
  reminders.setTable(table, 1);
  TEST_ASSERT_FALSE(reminders.update(true, at(2026, 12, 7, 9, 35, 1)));
  TEST_ASSERT_EQUAL_UINT8(0x01, reminders.showing());  // it shows with the date, no beep
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

static void test_keep_font_characters() {
  char text[] = "MOM\xE2\x80\x99S\tDAY ~!";  // a phone apostrophe and a tab
  keepFontCharacters(text);
  TEST_ASSERT_EQUAL_STRING("MOMSDAY ~!", text);
}

static void test_format_reminder() {
  char buf[REMINDER_MESSAGE_SIZE];
  Reminder christmas = { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS" };
  formatReminder(buf, sizeof(buf), christmas, 12);
  TEST_ASSERT_EQUAL_STRING("12 DAYS TO CHRISTMAS", buf);
  formatReminder(buf, sizeof(buf), christmas, 1);
  TEST_ASSERT_EQUAL_STRING("1 DAY TO CHRISTMAS", buf);
  formatReminder(buf, sizeof(buf), christmas, 0);
  TEST_ASSERT_EQUAL_STRING("TODAY: CHRISTMAS", buf);

  Reminder rent = { MONTHLY, 0, 1, 0, 10, 0, 0, "PAY THE RENT" };
  formatReminder(buf, sizeof(buf), rent, 0);
  TEST_ASSERT_EQUAL_STRING("PAY THE RENT", buf);

  Reminder tablets = { EVERY_DAY, 0, 0, 0, 9, 0, 0, "MOM\xE2\x80\x99S TABLETS" };
  formatReminder(buf, sizeof(buf), tablets, 0);
  TEST_ASSERT_EQUAL_STRING("MOMS TABLETS", buf);
}

static void test_format_reminder_keeps_32_characters() {
  // A config text that was too long for the field fills it with no end mark
  Reminder longText = { EVERY_DAY, 0, 0, 0, 9, 0, 255, "" };
  memset(longText.text, 'A', sizeof(longText.text));

  char expected[REMINDER_MESSAGE_SIZE] = "255 DAYS TO ";
  memset(expected + 12, 'A', 32);
  expected[44] = '\0';
  char buf[REMINDER_MESSAGE_SIZE];
  formatReminder(buf, sizeof(buf), longText, 255);
  TEST_ASSERT_EQUAL_STRING(expected, buf);  // the longest text fits

  char small[8];
  formatReminder(small, sizeof(small), longText, 0);
  TEST_ASSERT_EQUAL_STRING("TODAY: ", small);
}

// The constructor is constexpr, so the clock's global Reminders needs no start up
// code. If that is lost, this stops building.
static constexpr Reminders CONSTANT_REMINDERS(nullptr, nullptr, 0, MISSED_SECONDS);

static void test_reminders_made_at_build_time() {
  TEST_ASSERT_EQUAL_UINT8(0, CONSTANT_REMINDERS.showing());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_weekdays_and_every_day);
  RUN_TEST(test_once_on_its_date_only);
  RUN_TEST(test_monthly_day_31_falls_on_the_last_day_of_a_shorter_month);
  RUN_TEST(test_yearly_and_29_february);
  RUN_TEST(test_valid_reminder);
  RUN_TEST(test_bad_settings_never_fall);
  RUN_TEST(test_countdown_days);
  RUN_TEST(test_beeps_at_its_time_and_shows_until_cleared);
  RUN_TEST(test_a_scroll_over_its_minute_still_beeps);
  RUN_TEST(test_shows_until_the_day_ends);
  RUN_TEST(test_after_a_start_beeps_only_up_to_15_minutes_late);
  RUN_TEST(test_lost_time_and_a_test_time);
  RUN_TEST(test_clock_going_back_an_hour_does_not_beep_again);
  RUN_TEST(test_clear_leaves_later_reminders);
  RUN_TEST(test_new_reminder_list_keeps_the_cleared_days);
  RUN_TEST(test_new_reminder_list_shows_without_a_second_beep);
  RUN_TEST(test_reminder_added_to_an_empty_list_after_its_time_does_not_beep);
  RUN_TEST(test_keep_font_characters);
  RUN_TEST(test_format_reminder);
  RUN_TEST(test_format_reminder_keeps_32_characters);
  RUN_TEST(test_reminders_made_at_build_time);
  return UNITY_END();
}
