/**
 * @file ClockApi.cpp
 * @brief The parts of ClockApi.h that use several files: the debug line, and on the Wi-Fi
 * boards the start and the update of the Wi-Fi files, a settings change, Home Assistant and
 * what the web UI reads
 * @license MIT
 */

#include "ClockApi.h"

#include "ClockSetup.h"
#include "Alerts.h"
#include "ClockTime.h"
#include "Display.h"
#include "Firmware.h"
#include "Gps.h"
#include "HaClient.h"
#include "ImprovSerial.h"
#include "Position.h"
#include "Scrolls.h"
#include "Storage.h"
#include "WebUi.h"
#include "WifiNet.h"

void debugLine(const __FlashStringHelper* text) {
  #if ENABLE_SERIAL_DEBUG
  Serial.println(text);
  #else
  (void)text;
  #endif
}

#if HAS_WIFI
void wifiBegin() {
  Settings* settings = storageSettings();
  // The web UI runs on the server WifiNet owns. WifiNet answers "/" with the setup page
  // while the hotspot is open, and with the web UI page on the home network.
  netBegin(settings, webSendPage, webCloseLive);
  webBegin(netServer(), settings);
  improvBegin(settings);
  haBegin(settings, netHostName());
}

void wifiUpdate(uint32_t now) {
  netUpdate(now, gpsHasTime());
  // Also with the server off: power saving may turn the radio off while a restart into
  // a new firmware is due. millis(), not now: netUpdate() may just have handled a request
  // that set a later time.
  webLoop(millis());
  improvUpdate(now);
  haUpdate(now, netOnline());
  fwUpdate(now, netOnline());
  syncClockFromNtp();
  saveSettingsWhenDue(now);
}

/**
 * Applies what the setup page or the web UI changed, and saves it a few seconds later.
 * @param changed CHANGED_ bits from Settings.h, 0 when only the time format may have changed (the setup page)
 */
void clockSettingsChanged(uint16_t changed, bool format24) {
  const Settings& settings = *storageSettings();
  if (format24 != clockIs24Hour()) {
    useTimeFormat(format24);
    writeTimeFormat(format24);
    scrollFormatLater();
    redrawClock();  // all digits are drawn again
  }
  if (changed & CHANGED_ZONE) {
    netZoneChanged();
    forgetSunTimes();
    redrawClock();
    alarmsTimeJumped();  // alarms the new local time jumped over do not ring
    remindersTimeJumped();
  }
  if (changed & CHANGED_POSITION) {
    loadPosition();  // the web UI changed it in the settings
    forgetSunTimes();
  }
  if (changed & CHANGED_BRIGHTNESS) {
    lightRangeFromSettings();
    updateBrightness();
  }
  if (changed & CHANGED_CHIME) chimeFromSettings();
  if (changed & CHANGED_POWER) {
    netPowerSaving(settings.powerSaving, millis());
    cpuSpeed(settings.powerSaving);
  }
  clockSaveLater();
}

bool clockSettingsForm(const FormField* fields, uint8_t count, const char** error) {
  bool format24 = clockIs24Hour();
  uint16_t changed = 0;
  if (!applySettingsForm(fields, count, storageSettings(), &format24, &changed, error)) return false;
  clockSettingsChanged(changed, format24);
  return true;
}

bool clockHaForm(const FormField* fields, uint8_t count, const char** error) {
  uint16_t changed = 0;
  if (!applyHaForm(fields, count, storageSettings(), &changed, error)) return false;
  clockSettingsChanged(changed & CHANGED_POWER, clockIs24Hour());  // saves, and turns power saving off
  haSettingsSaved(changed & CHANGED_HA);  // a save also tries again at once
  return true;
}

/** What Home Assistant shows */
void clockHaStates(HaStates* states) {
  const Settings& settings = *storageSettings();
  states->day = settings.dayBrightness;
  states->night = settings.nightBrightness;
  states->mode = settings.brightnessMode;
  states->chime = settings.hourlyChime != 0;
  states->ringing = alarmRinging();
  states->source = timeSourceNow();
  states->sats = (uint8_t)countSatsInView();
  memcpy(states->text, messageText(), sizeof(states->text));  // "" when none shows
}

/** A command from Home Assistant, as the web UI would do it */
void clockHaCommand(const HaCommand& command) {
  Settings& settings = *storageSettings();
  uint16_t changed = 0;
  switch (command.kind) {
    case HA_COMMAND_TEXT:
      clockShowMessage(command.text, 0);
      return;
    case HA_COMMAND_STOP:
      stopAlarmFromHomeAssistant();
      return;
    case HA_COMMAND_DAY:
      settings.dayBrightness = command.value;
      changed = CHANGED_BRIGHTNESS;
      break;
    case HA_COMMAND_NIGHT:
      settings.nightBrightness = command.value;
      changed = CHANGED_BRIGHTNESS;
      break;
    case HA_COMMAND_MODE:
      settings.brightnessMode = command.value;
      changed = CHANGED_BRIGHTNESS;
      break;
    case HA_COMMAND_CHIME:
      settings.hourlyChime = command.value;
      changed = CHANGED_CHIME;
      break;
    default:
      return;
  }
  clockSettingsChanged(changed, clockIs24Hour());
}

/** The clock part of the web UI state. */
void clockStateView(StateView* view) {
  uint32_t now = millis();
  timeFillView(view, now);
  view->gpsData = gpsSendingData();
  view->satsSeen = countSatsInView();
  view->satsUsed = gpsSatsUsed();
  view->gpsFix = gpsHasFix();
  alarmsFillView(view);
  messageFillView(view, now);
  displayFillView(view);
}

/** The clock part of GET /api/system. */
void clockSystemView(SystemView* view) {
  view->gpsChars = gpsChars();
  view->gpsGood = gpsGoodSentences();
  view->gpsBad = gpsBadSentences();
  view->light = ldrRead();  // read now, in any brightness mode: one read per request
  view->lightMax = 1023;  // ldrRead() reads 10 bits on every board (board.h)
}

/** The clock part of GET /api/pins. */
void clockPinsView(PinsView* view) {
  view->modules = MATRIX_MODULES;
}
#endif
