// CI only: the Nano with the most config.h can hold, so CI fails when it stops fitting.
// 4 alarms, 8 reminders with texts of 31 or 32 characters (32 is the most), the chime, and the debug log on.
#define ALARM_LIST  { 6, 30, MONDAY_TO_FRIDAY }, { 8, 0, WEEKEND }, { 7, 15, EVERY_DAY }, { 21, 45, MONDAY | THURSDAY }
#define REMINDER_LIST \
  { YEARLY, 0, 25, 12, 9, 0, 10, "CHRISTMAS DAY WITH THE FAMILY OK" }, \
  { MONTHLY, 0, 1, 0, 10, 0, 0, "PAY THE RENT AND THE POWER BILLS" }, \
  { ONCE, 2027, 14, 11, 8, 30, 30, "DIWALI LIGHTS AND SWEETS AT HOME" }, \
  { EVERY_DAY, 0, 0, 0, 22, 0, 0, "TAKE THE EVENING TABLETS NOW OK" }, \
  { MONDAY | THURSDAY, 0, 0, 0, 7, 0, 0, "PUT THE GREEN BIN OUT FOR PICKUP" }, \
  { YEARLY, 0, 29, 2, 9, 0, 5, "LEAP DAY BIRTHDAY PARTY AT HOME" }, \
  { MONTHLY, 0, 31, 0, 18, 0, 0, "MONTH END ACCOUNTS AND THE TAXES" }, \
  { WEEKEND, 0, 0, 0, 10, 0, 0, "WATER THE PLANTS ON THE BALCONY" }
#define ENABLE_HOURLY_CHIME  true
