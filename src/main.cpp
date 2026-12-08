/**
 * @file main.cpp
 * @brief GPS clock with a 32x8 LED matrix (4 MAX7219 modules).
 *
 * What it does:
 * - Takes the time from the GPS and adds the time zone offset. It needs only the GPS
 *   time, not a position fix, so it works indoors.
 * - Shows hours and minutes. A digit slides in when it changes and the colon blinks.
 *   In 12 hour mode the bottom right pixel is on after noon (PM).
 * - Every DATE_DISPLAY_INTERVAL_MS it scrolls the date and today's reminders, then one
 *   of these in turn: the moon phase with a picture of the moon, sunrise and sunset,
 *   the satellites in view, or the countdowns.
 * - Saves the GPS position the first time it has a fix, and again when it moves more
 *   than 1 km. Sunrise and sunset come from the saved one, so they work indoors.
 * - Keeps its own clock: after the GPS time stops it runs on for CLOCK_HOLDOVER_MS
 *   (1 hour). Then it scrolls "WAITING FOR GPS TIME" and the satellites in view.
 *   Without any GPS data it scrolls NO_GPS_DATA_MESSAGE.
 * - Lower brightness at night: by the hours, or from sunset to sunrise. Or the brightness
 *   follows a light sensor (LDR).
 * - Alarms from config.h, or from the web UI on the Wi-Fi boards. The time blinks and the buzzer sounds. A short press of
 *   the button snoozes, a 2 second hold stops it for the day. A short press with
 *   no alarm scrolls the date now.
 * - Reminders from config.h, or from the web UI on the Wi-Fi boards: a beep and a scroll at their time. Then they scroll with
 *   the date until a short press clears them or the day ends.
 * - An hourly chime, off by default.
 * - 12 or 24 hour format. Nano: cut the power during the start up animation 5 times in
 *   a row, and the next start switches the format. Wi-Fi boards: the setup page or the web UI.
 * - Wi-Fi boards (ESP32, D1 mini): a setup hotspot to pick the Wi-Fi, the time from the
 *   internet (NTP) while the GPS gives none, and a time zone rule with daylight saving.
 *   A 5 second hold scrolls the address and the web PIN, a 10 second hold opens the
 *   hotspot. The Wi-Fi code is in WifiNet.cpp.
 * - Wi-Fi boards: a web UI on the home network (WebUi.cpp) with the live matrix, the
 *   settings, the alarms, the reminders, a message to scroll, the Wi-Fi network, the time
 *   from the phone and the PIN. Its settings replace the config.h values (Storage.cpp);
 *   config.h gives their first values.
 *
 * Settings are in config.h, pins in board.h, and the logic that needs no hardware
 * (date maths, moon, sun, light sensor, text, alarms, reminders, button, sounds, the rule
 * table) in lib/ClockLogic. What only the Wi-Fi boards use (the message, Wi-Fi rules,
 * saved settings, time zones, the web replies) is in lib/WifiLogic.
 * This file runs setup(), loop(), waitMs() and serviceEvents(). Each job has its own file:
 * Storage (EEPROM and settings), Gps, ClockTime, Position (sun times), Display (matrix,
 * brightness, scroll), Scrolls (what scrolls), Alerts (alarms, reminders, button, buzzer)
 * and ClockApi (what the Wi-Fi files call).
 *
 * @author zeevy
 * @license MIT
 */

#include <Arduino.h>

#include "ClockSetup.h"
#include "Alerts.h"
#include "ClockApi.h"
#include "ClockTime.h"
#include "Display.h"
#include "Firmware.h"
#include "Gps.h"
#include "Position.h"
#include "Scrolls.h"
#include "Storage.h"
#include "WifiNet.h"

const unsigned long CLOCK_REFRESH_MS = 500;     // The clock is redrawn and the colon toggles this often

static void serviceEvents();

/**
 * Waits like delay(), but keeps reading the GPS and runs serviceEvents(), so no
 * characters are lost and the alarms, the button and the buzzer keep going.
 * It ends early when a scroll is stopped (stopScroll()), so a scroll can stop for an
 * alarm or a reminder.
 * delay(1), not yield(), so lower priority tasks (the ESP32 idle task) also run
 * during a long scroll.
 */
void waitMs(unsigned long ms) {
  unsigned long start = millis();
  uint8_t breaks = scrollBreakCount();
  do {
    readGps();
    serviceEvents();
    if (scrollBreakCount() != breaks) return;
    delay(1);
  } while (millis() - start < ms);
}

/**
 * Runs everything that must not wait for a scroll to end: the own clock, the position,
 * the light sensor, the button, the alarms, the reminders, the chime and the buzzer.
 * Called from waitMs() about every millisecond.
 */
static void serviceEvents() {
  uint32_t now = millis();

  syncClockFromGps();
  wifiUpdate(now);
  updateClock(now);
  #if USE_SUN
  updatePosition();
  #endif
  #if USE_LDR
  readLightSensor(now);
  #endif

  #if ENABLE_SERIAL_DEBUG || HAS_WIFI
  readSerial();
  #endif

  updateAlerts(now);
}

void setup() {
  #if HAS_WIFI
  fwBegin();  // first: a new firmware that hangs in setup() still goes back to the old one
  #endif
  #if ENABLE_SERIAL_DEBUG || HAS_WIFI
  #if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  // Serial on the chip's own USB port (S3 super mini, C3). Plugged into a computer with no
  // program reading the port, each print waited up to 2 s and the web page stopped
  // answering. Now a print never waits and is dropped when nobody reads. 2 KB holds the
  // longest Improv reply, the network list.
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
  #endif
  Serial.begin(115200);  // the Wi-Fi boards also take the install page's Wi-Fi setup here
  #endif
  storageBegin();
  #if HAS_WIFI
  loadSettings();
  pinsStart(storageSettings()->pins);  // the pins from the Hardware screen, before any pin starts
  #endif
  gpsBegin();
  pinMode(buttonPin(), INPUT_PULLUP);
  buzzerBegin();
  ldrBegin();
  #if HAS_WIFI
  if (storageSettings()->powerSaving) cpuSpeed(true);
  chimeFromSettings();
  lightRangeFromSettings();
  #endif
  loadEventDays();
  #if HAS_WIFI
  useEventLists();
  #endif
  #if USE_SUN
  loadPosition();
  #endif

  displayBegin();

  useTimeFormat(readTimeFormat());
  wifiBegin();
  #if !HAS_WIFI
  checkPowerCycles();
  #endif

  // Start up animation: random pixels light up. It also gives time to cut the power
  // again for the 12/24 hour switch.
  showSparkle();

  scrollWelcome();
  #if !HAS_WIFI
  startNotCutShort();
  #endif
}

void loop() {
  readGps();
  serviceEvents();
  #if HAS_WIFI
  if (firmwareBarShown()) return;  // a new firmware is written: the bar stays until the restart
  #endif

  #if ENABLE_SERIAL_DEBUG
  static unsigned long lastStatusMs = 0;
  if (millis() - lastStatusMs >= GPS_STATUS_INTERVAL_MS) {
    lastStatusMs = millis();
    printGpsStatus();
  }
  #endif

  // A press while the clock has no time is dropped: there is no date to show
  PressAction action = takePendingAction();

  #if HAS_WIFI
  bool wifiScrolled = scrollWifiTexts(action);
  // A message from the web UI waits while an alarm rings or a reminder waits to scroll
  if (messageShowing() && !alarmRinging() && !reminderWaiting()) showMessage();
  #endif

  if (timeIsValid()) {
    // A reminder at its time beeps and scrolls. It waits while an alarm rings.
    if (takeReminderBeep()) scrollTodaysReminders();
    if (action == ACTION_SCROLL_INFO) scrollDateAndInfo();
    if (action == ACTION_SHOW_SNOOZE) scrollSnoozeTime();

    static unsigned long lastClockMs = 0;
    if (millis() - lastClockMs >= CLOCK_REFRESH_MS) {
      lastClockMs = millis();
      if (alarmRinging()) drawRingingClock();
      else drawClock();
    }

    // The info scroll waits while an alarm rings or a message shows
    static unsigned long lastDateMs = 0;
    if (millis() - lastDateMs >= infoEveryMs() && !alarmRinging() && !messageShowing()) {
      lastDateMs = millis();
      scrollDateAndInfo();
    }
  } else if (gpsSendingData()) {
    // The GPS works but has no time yet
    scrollWaitingForTime();
  #if HAS_WIFI
  } else if (netHotspotOpen()) {
    // No time and the hotspot is open: how to set the clock up helps most
    if (!wifiScrolled) {
      char text[72];
      netHotspotText(text, sizeof(text));
      scrollText(text);
    }
  #endif
  } else {
    // The GPS sends nothing useful: wiring, power or baud rate problem
    scrollText(F(NO_GPS_DATA_MESSAGE));
  }
}
