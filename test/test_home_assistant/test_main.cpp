// Home Assistant: the discovery messages, the commands from Home Assistant and the
// wait between tries to reach the broker.

#include <string.h>
#include <unity.h>

#include "ClockLogic.h"
#include "HomeAssistant.h"
#include "WebForm.h"
#include "WebJson.h"

void setUp() {}
void tearDown() {}

static const HaDevice DEVICE = { "1a2b", "v2.1.0", "esp32s3", "192.168.1.20", "gps-led-clock" };

static HaCommand command(const char* topic, const char* payload) {
  return haCommand(topic, reinterpret_cast<const uint8_t*>(payload), strlen(payload), "1a2b");
}

// A setting checked and applied the way the clock does it: by the web settings form.
// false when the command is not a setting or the form refuses it.
static bool applySetting(const HaCommand& c, Settings* settings) {
  if (c.kind != HA_COMMAND_SETTING) return false;
  FormField field = { c.field, c.text };
  bool is24Hour = true;
  uint16_t changed = 0;
  FlashText error = nullptr;
  return applySettingsForm(&field, 1, settings, CpuSpeeds{ 240, 240 }, &is24Hour, &changed, &error);
}

// A message checked the way the clock does it: by the web message form
static bool message(const HaCommand& c, char* shown) {
  uint8_t minutes = 0;
  FlashText error = nullptr;
  return c.kind == HA_COMMAND_TEXT && messageForm(c.text, nullptr, shown, &minutes, &error);
}

static void test_discovery_topics() {
  char topic[HA_TOPIC_SIZE];
  TEST_ASSERT_TRUE(haDiscoveryTopic(HA_TEXT, "1a2b", topic, sizeof(topic)));
  TEST_ASSERT_EQUAL_STRING("homeassistant/text/gps_clock_1a2b/txt/config", topic);
  TEST_ASSERT_TRUE(haDiscoveryTopic(HA_RINGING, "1a2b", topic, sizeof(topic)));
  TEST_ASSERT_EQUAL_STRING("homeassistant/binary_sensor/gps_clock_1a2b/ring/config", topic);
  TEST_ASSERT_TRUE(haDiscoveryTopic(HA_SATS, "1a2b", topic, sizeof(topic)));
  TEST_ASSERT_EQUAL_STRING("homeassistant/sensor/gps_clock_1a2b/sats/config", topic);
  TEST_ASSERT_FALSE(haDiscoveryTopic(HA_ENTITIES, "1a2b", topic, sizeof(topic)));
  TEST_ASSERT_FALSE(haDiscoveryTopic(HA_TEXT, "1a2b", topic, 20));  // too small: refused, not cut
}

static void test_first_message_has_the_whole_device() {
  char payload[HA_BUFFER_SIZE];
  TEST_ASSERT_TRUE(haDiscoveryPayload(HA_TEXT, DEVICE, payload, sizeof(payload)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"name\":\"Scroll text\",\"uniq_id\":\"gps_clock_1a2b_txt\",\"ic\":\"mdi:message-text-outline\","
      "\"stat_t\":\"gps_clock/1a2b/txt\",\"cmd_t\":\"gps_clock/1a2b/txt/set\",\"avty_t\":\"gps_clock/1a2b/status\","
      "\"max\":32,\"dev\":{\"ids\":\"gps_clock_1a2b\",\"name\":\"GPS Clock\",\"mf\":\"gps-led-clock\","
      "\"mdl\":\"32x8 LED GPS clock\",\"hw\":\"esp32s3\",\"sw\":\"v2.1.0\",\"cu\":\"http://192.168.1.20/\"},"
      "\"o\":{\"name\":\"gps-led-clock\"}}",
      payload);
}

static void test_other_messages_name_the_device_by_its_id() {
  char payload[HA_BUFFER_SIZE];
  TEST_ASSERT_TRUE(haDiscoveryPayload(HA_MODE, DEVICE, payload, sizeof(payload)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"name\":\"Dim by\",\"uniq_id\":\"gps_clock_1a2b_mode\",\"ic\":\"mdi:theme-light-dark\",\"ent_cat\":\"config\","
      "\"stat_t\":\"gps_clock/1a2b/mode\",\"cmd_t\":\"gps_clock/1a2b/mode/set\",\"avty_t\":\"gps_clock/1a2b/status\","
      "\"ops\":[\"Sun\",\"Hours\",\"Light sensor\"],\"dev\":{\"ids\":\"gps_clock_1a2b\",\"name\":\"GPS Clock\"},"
      "\"o\":{\"name\":\"gps-led-clock\"}}",
      payload);

  TEST_ASSERT_TRUE(haDiscoveryPayload(HA_STOP, DEVICE, payload, sizeof(payload)));
  TEST_ASSERT_NULL(strstr(payload, "stat_t"));  // a button has no state
  TEST_ASSERT_NOT_NULL(strstr(payload, "\"cmd_t\":\"gps_clock/1a2b/stop/set\""));

  TEST_ASSERT_TRUE(haDiscoveryPayload(HA_RINGING, DEVICE, payload, sizeof(payload)));
  TEST_ASSERT_NULL(strstr(payload, "cmd_t"));  // a sensor takes no command
  TEST_ASSERT_NOT_NULL(strstr(payload, "\"stat_t\":\"gps_clock/1a2b/ring\""));

  TEST_ASSERT_TRUE(haDiscoveryPayload(HA_DAY, DEVICE, payload, sizeof(payload)));
  TEST_ASSERT_NOT_NULL(strstr(payload, "\"min\":0,\"max\":15,\"mode\":\"slider\""));
  TEST_ASSERT_TRUE(haDiscoveryPayload(HA_SATS, DEVICE, payload, sizeof(payload)));
  TEST_ASSERT_NOT_NULL(strstr(payload, "\"ent_cat\":\"diagnostic\""));
  TEST_ASSERT_NOT_NULL(strstr(payload, "\"stat_cla\":\"measurement\""));
}

static void test_every_message_fits_the_buffer_with_the_longest_values() {
  // The MQTT packet holds a 5 byte header at most, the 2 byte topic length, the topic and the payload
  const char name[HA_NAME_SIZE] = "abcdefghijklmnopqrstuvwxyz-12345";
  const HaDevice longest = { "ffff", "v20.10.10-rc10-120-g0123456-dirty", "lolin_s2_mini", "255.255.255.255", name };
  for (uint8_t e = 0; e < HA_ENTITIES; e++) {
    char topic[HA_TOPIC_SIZE];
    char payload[HA_BUFFER_SIZE];
    TEST_ASSERT_TRUE(haDiscoveryTopic(static_cast<HaEntity>(e), longest.id, topic, sizeof(topic)));
    TEST_ASSERT_TRUE(haDiscoveryPayload(static_cast<HaEntity>(e), longest, payload, sizeof(payload)));
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(HA_BUFFER_SIZE, 7 + strlen(topic) + strlen(payload));
  }
  // With no address there is no link to the web page
  const HaDevice noAddress = { "1a2b", "v2.1.0", "esp32s3", nullptr, "gps-led-clock" };
  char payload[HA_BUFFER_SIZE];
  TEST_ASSERT_TRUE(haDiscoveryPayload(HA_TEXT, noAddress, payload, sizeof(payload)));
  TEST_ASSERT_NULL(strstr(payload, "\"cu\""));
  TEST_ASSERT_FALSE(haDiscoveryPayload(HA_TEXT, DEVICE, payload, 100));
}

static void test_state_status_and_command_topics() {
  char topic[HA_TOPIC_SIZE];
  TEST_ASSERT_TRUE(haStateTopic(HA_DAY, "1a2b", topic, sizeof(topic)));
  TEST_ASSERT_EQUAL_STRING("gps_clock/1a2b/day", topic);
  TEST_ASSERT_TRUE(haStateTopic(HA_TEXT, "1a2b", topic, sizeof(topic)));
  TEST_ASSERT_EQUAL_STRING("gps_clock/1a2b/txt", topic);
  TEST_ASSERT_FALSE(haStateTopic(HA_STOP, "1a2b", topic, sizeof(topic)));
  haStatusTopic("1a2b", topic, sizeof(topic));
  TEST_ASSERT_EQUAL_STRING("gps_clock/1a2b/status", topic);
  haCommandFilter("1a2b", topic, sizeof(topic));
  TEST_ASSERT_EQUAL_STRING("gps_clock/1a2b/+/set", topic);
}

static void test_names() {
  TEST_ASSERT_EQUAL_STRING("Hours", haModeName(0));
  TEST_ASSERT_EQUAL_STRING("Sun", haModeName(1));
  TEST_ASSERT_EQUAL_STRING("Light sensor", haModeName(2));
  TEST_ASSERT_EQUAL_STRING("Sun", haModeName(9));
  TEST_ASSERT_EQUAL_STRING("None", haSourceName(TIME_FROM_NONE));
  TEST_ASSERT_EQUAL_STRING("GPS", haSourceName(TIME_FROM_GPS));
  TEST_ASSERT_EQUAL_STRING("NTP", haSourceName(TIME_FROM_NTP));
  TEST_ASSERT_EQUAL_STRING("Phone", haSourceName(TIME_FROM_PHONE));
  TEST_ASSERT_EQUAL_STRING("Test", haSourceName(TIME_FROM_TEST));
  TEST_ASSERT_EQUAL_STRING("None", haSourceName(99));
}

static void test_text_command() {
  HaCommand c = command("gps_clock/1a2b/txt/set", "Tea is ready");
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_TEXT, c.kind);
  TEST_ASSERT_EQUAL_STRING("Tea is ready", c.text);
  char shown[REMINDER_TEXT_SIZE];
  TEST_ASSERT_TRUE(message(c, shown));
  TEST_ASSERT_EQUAL_STRING("Tea is ready", shown);

  c = command("gps_clock/1a2b/txt/set", "It\xE2\x80\x99s 5 \xE2\x80\x93 go\xF0\x9F\x98\x80");  // curly quote, dash, emoji
  TEST_ASSERT_TRUE(message(c, shown));
  TEST_ASSERT_EQUAL_STRING("It's 5 - go", shown);

  TEST_ASSERT_TRUE(message(command("gps_clock/1a2b/txt/set", "12345678901234567890123456789012"), shown));  // 32: the most
  TEST_ASSERT_FALSE(message(command("gps_clock/1a2b/txt/set", "123456789012345678901234567890123"), shown));  // 33: refused, not cut
  TEST_ASSERT_FALSE(message(command("gps_clock/1a2b/txt/set", ""), shown));
  TEST_ASSERT_FALSE(message(command("gps_clock/1a2b/txt/set", "\xF0\x9F\x98\x80"), shown));  // only an emoji: nothing to show

  char longest[200];
  memset(longest, 'a', sizeof(longest));
  HaCommand far = haCommand("gps_clock/1a2b/txt/set", reinterpret_cast<const uint8_t*>(longest), sizeof(longest), "1a2b");
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_NONE, far.kind);
}

static void test_brightness_commands() {
  Settings settings;
  settingsDefaults(&settings);
  HaCommand c = command("gps_clock/1a2b/day/set", "7");
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_SETTING, c.kind);
  TEST_ASSERT_EQUAL_STRING("dayBri", c.field);
  TEST_ASSERT_TRUE(applySetting(c, &settings));
  TEST_ASSERT_EQUAL_UINT8(7, settings.dayBrightness);

  c = command("gps_clock/1a2b/night/set", "0");
  TEST_ASSERT_EQUAL_STRING("nightBri", c.field);
  TEST_ASSERT_TRUE(applySetting(c, &settings));
  TEST_ASSERT_EQUAL_UINT8(0, settings.nightBrightness);

  c = command("gps_clock/1a2b/night/set", "15.0");  // as some tools send it
  TEST_ASSERT_EQUAL_STRING("15", c.text);
  TEST_ASSERT_TRUE(applySetting(c, &settings));
  TEST_ASSERT_EQUAL_UINT8(15, settings.nightBrightness);
  TEST_ASSERT_TRUE(applySetting(command("gps_clock/1a2b/day/set", "3."), &settings));
  TEST_ASSERT_EQUAL_UINT8(3, settings.dayBrightness);

  const char* const bad[] = { "16", "-1", "", "7.5", "abc", "7 ", " 7", "1000000000000", ".0", "7.0.0" };
  for (const char* value : bad) {
    TEST_ASSERT_FALSE_MESSAGE(applySetting(command("gps_clock/1a2b/day/set", value), &settings), value);
  }
  TEST_ASSERT_EQUAL_UINT8(3, settings.dayBrightness);  // a refused value changes nothing
}

static void test_mode_chime_stop_and_birth_commands() {
  Settings settings;
  settingsDefaults(&settings);
  HaCommand c = command("gps_clock/1a2b/mode/set", "Light sensor");
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_SETTING, c.kind);
  TEST_ASSERT_EQUAL_STRING("briMode", c.field);
  TEST_ASSERT_EQUAL_STRING("ldr", c.text);
  TEST_ASSERT_TRUE(applySetting(c, &settings));
  TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_LDR, settings.brightnessMode);
  TEST_ASSERT_TRUE(applySetting(command("gps_clock/1a2b/mode/set", "Hours"), &settings));
  TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_HOURS, settings.brightnessMode);
  TEST_ASSERT_TRUE(applySetting(command("gps_clock/1a2b/mode/set", "Sun"), &settings));
  TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_SUN, settings.brightnessMode);
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_NONE, command("gps_clock/1a2b/mode/set", "sun").kind);

  c = command("gps_clock/1a2b/chime/set", "ON");
  TEST_ASSERT_EQUAL_STRING("chime", c.field);
  TEST_ASSERT_TRUE(applySetting(c, &settings));
  TEST_ASSERT_EQUAL_UINT8(1, settings.hourlyChime);
  TEST_ASSERT_TRUE(applySetting(command("gps_clock/1a2b/chime/set", "OFF"), &settings));
  TEST_ASSERT_EQUAL_UINT8(0, settings.hourlyChime);
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_NONE, command("gps_clock/1a2b/chime/set", "on").kind);
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_NONE, command("gps_clock/1a2b/chime/set", "1").kind);

  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_STOP, command("gps_clock/1a2b/stop/set", "PRESS").kind);
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_NONE, command("gps_clock/1a2b/stop/set", "").kind);

  c = command("homeassistant/status", "online");
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_BIRTH, c.kind);
  TEST_ASSERT_EQUAL_STRING("", c.text);
  TEST_ASSERT_EQUAL_UINT8(HA_COMMAND_NONE, command("homeassistant/status", "offline").kind);
}

static void test_commands_for_others_are_ignored() {
  const char* const topics[] = {
    "gps_clock/9f9f/day/set",   // another clock
    "gps_clock/1a2b/day",       // a state, not a command
    "gps_clock/1a2b/day/set/x",
    "gps_clock/1a2b/ring/set",  // a sensor takes no command
    "gps_clock/1a2b/sats/set",
    "gps_clock/1a2b/dayx/set",
    "gps_clock/1a2b/da/set",
    "gps_clock/1a2b//set",
    "gps_clock/1a2b/",
    "other/1a2b/day/set",
  };
  for (const char* topic : topics) TEST_ASSERT_EQUAL_UINT8_MESSAGE(HA_COMMAND_NONE, command(topic, "7").kind, topic);
}

static void test_retry_waits_grow_to_5_minutes() {
  HaRetry retry;
  TEST_ASSERT_TRUE(retry.due(0));
  const uint32_t waits[] = { 30, 60, 120, 240, 300, 300 };
  uint32_t now = 1000;
  for (uint32_t seconds : waits) {
    retry.failed(now);
    TEST_ASSERT_FALSE(retry.due(now));
    TEST_ASSERT_EQUAL_UINT32(seconds, retry.secondsLeft(now));
    TEST_ASSERT_EQUAL_UINT32(1, retry.secondsLeft(now + seconds * 1000 - 1));
    TEST_ASSERT_FALSE(retry.due(now + seconds * 1000 - 1));
    TEST_ASSERT_TRUE(retry.due(now + seconds * 1000));
    TEST_ASSERT_EQUAL_UINT32(0, retry.secondsLeft(now + seconds * 1000));
    now += seconds * 1000;
  }

  retry.succeeded();
  TEST_ASSERT_TRUE(retry.due(now));
  retry.failed(now);
  TEST_ASSERT_EQUAL_UINT32(30, retry.secondsLeft(now));

  // Across the millis() wrap after 49.7 days
  HaRetry wrap;
  const uint32_t start = 0xFFFFF000UL;
  wrap.failed(start);
  TEST_ASSERT_FALSE(wrap.due(0x00001000UL));
  TEST_ASSERT_TRUE(wrap.due(start + 30000U));  // 0x000065B0 after the wrap
}

static HaStates sampleStates() {
  HaStates states = { 9, 2, BRIGHTNESS_LDR, true, false, TIME_FROM_GPS, 7, "" };
  return states;
}

/** The entities take() gives, as one text: "day night mode" */
static const char* taken(HaStateSender& sender, const HaStates& now, uint32_t nowMs) {
  static char names[96];
  static const char* const NAMES[] = { "text", "day", "night", "mode", "chime", "stop", "ringing", "source", "sats" };
  HaEntity out[HA_STATE_ENTITIES];
  uint8_t count = sender.take(now, nowMs, out);
  names[0] = '\0';
  for (uint8_t i = 0; i < count; i++) {
    if (i > 0) strcat(names, " ");
    strcat(names, NAMES[out[i]]);
  }
  return names;
}

static void test_states_all_go_out_first_then_only_changes() {
  HaStateSender sender;
  HaStates now = sampleStates();
  TEST_ASSERT_TRUE(sender.due(0));
  TEST_ASSERT_EQUAL_STRING("day night mode chime ringing source text sats", taken(sender, now, 1000));
  TEST_ASSERT_EQUAL_STRING("", taken(sender, now, 2000));
  now.day = 10;
  TEST_ASSERT_EQUAL_STRING("day", taken(sender, now, 3000));
  now.ringing = true;
  strcpy(now.text, "HELLO");
  TEST_ASSERT_EQUAL_STRING("ringing text", taken(sender, now, 4000));
  now.text[0] = '\0';  // the message ended
  TEST_ASSERT_EQUAL_STRING("text", taken(sender, now, 5000));
  sender.sendAll();  // after the discovery messages again
  TEST_ASSERT_EQUAL_STRING("day night mode chime ringing source text sats", taken(sender, now, 6000));
}

static void test_states_every_500_ms_or_at_once_after_a_command() {
  HaStateSender sender;
  HaStates now = sampleStates();
  taken(sender, now, 10000);
  TEST_ASSERT_FALSE(sender.due(10499));
  TEST_ASSERT_TRUE(sender.due(10500));
  sender.sendSoon(10100);
  TEST_ASSERT_TRUE(sender.due(10100));
  const uint32_t nearWrap = 0xFFFFFF00UL;
  taken(sender, now, nearWrap);  // across the millis() wrap
  TEST_ASSERT_FALSE(sender.due(nearWrap + 499));
  TEST_ASSERT_TRUE(sender.due(nearWrap + 500));
}

static void test_satellite_count_at_most_once_a_minute() {
  HaStateSender sender;
  HaStates now = sampleStates();
  taken(sender, now, 1000);  // all, with the count: the minute starts here
  now.sats = 8;
  TEST_ASSERT_EQUAL_STRING("", taken(sender, now, 60000));
  now.day = 3;
  TEST_ASSERT_EQUAL_STRING("day", taken(sender, now, 60999));  // the held count does not hold others
  TEST_ASSERT_EQUAL_STRING("sats", taken(sender, now, 61000));  // the held change goes out a minute on
  now.sats = 9;
  TEST_ASSERT_EQUAL_STRING("", taken(sender, now, 120999));
  TEST_ASSERT_EQUAL_STRING("sats", taken(sender, now, 121000));
}

static void test_state_values() {
  HaStates states = sampleStates();
  strcpy(states.text, "HELLO");
  states.sats = 255;
  char number[4];
  TEST_ASSERT_EQUAL_STRING("9", haStateValue(HA_DAY, states, number));
  TEST_ASSERT_EQUAL_STRING("2", haStateValue(HA_NIGHT, states, number));
  TEST_ASSERT_EQUAL_STRING("255", haStateValue(HA_SATS, states, number));
  TEST_ASSERT_EQUAL_STRING("Light sensor", haStateValue(HA_MODE, states, number));
  TEST_ASSERT_EQUAL_STRING("ON", haStateValue(HA_CHIME, states, number));
  TEST_ASSERT_EQUAL_STRING("OFF", haStateValue(HA_RINGING, states, number));
  TEST_ASSERT_EQUAL_STRING("GPS", haStateValue(HA_SOURCE, states, number));
  TEST_ASSERT_EQUAL_STRING("HELLO", haStateValue(HA_TEXT, states, number));
  TEST_ASSERT_EQUAL_STRING("", haStateValue(HA_STOP, states, number));  // a button has no state
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_discovery_topics);
  RUN_TEST(test_first_message_has_the_whole_device);
  RUN_TEST(test_other_messages_name_the_device_by_its_id);
  RUN_TEST(test_every_message_fits_the_buffer_with_the_longest_values);
  RUN_TEST(test_state_status_and_command_topics);
  RUN_TEST(test_names);
  RUN_TEST(test_text_command);
  RUN_TEST(test_brightness_commands);
  RUN_TEST(test_mode_chime_stop_and_birth_commands);
  RUN_TEST(test_commands_for_others_are_ignored);
  RUN_TEST(test_retry_waits_grow_to_5_minutes);
  RUN_TEST(test_states_all_go_out_first_then_only_changes);
  RUN_TEST(test_states_every_500_ms_or_at_once_after_a_command);
  RUN_TEST(test_satellite_count_at_most_once_a_minute);
  RUN_TEST(test_state_values);
  return UNITY_END();
}
