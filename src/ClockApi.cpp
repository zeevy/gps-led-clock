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

#if ENABLE_SERIAL_DEBUG && HAS_WIFI
// One log line, sent in one write at its end. A longer line goes in pieces of the buffer size.
class SerialLine : public Print {
 public:
  using Print::write;
  size_t write(uint8_t c) override {
    line_[used_++] = c;
    if (c == '\n' || used_ == sizeof(line_)) {
      Serial.write(line_, used_);
      used_ = 0;
    }
    return 1;
  }

 private:
  uint8_t line_[128];
  uint8_t used_ = 0;
};

static SerialLine serialLine;

Print& logOut() {
  return serialLine;
}
#endif

void debugLine(const __FlashStringHelper* text) {
  #if ENABLE_SERIAL_DEBUG
  logOut().println(text);
  #else
  (void)text;
  #endif
}

#if HAS_WIFI
void wifiBegin() {
  Settings* settings = storageSettings();
  // The web UI runs on the server WifiNet owns. WifiNet answers "/" with the setup page
  // while the hotspot is open, and with the web UI page on the home network.
  netBegin(settings, webSendPage, webCloseKept);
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
 * Applies what the setup page, the web UI or Home Assistant changed, and saves it later.
 * @param changed CHANGED_ bits from Settings.h, 0 when only the time format may have changed (the setup page)
 * @param fromHa saved on the long Home Assistant timer, not a few seconds later
 */
void clockSettingsChanged(uint16_t changed, bool format24, bool fromHa) {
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
  if (changed & CHANGED_POWER) netPowerSaving(settings.powerSaving, millis());
  if (changed & (CHANGED_POWER | CHANGED_CPU)) cpuSpeedFromSettings();
  if (fromHa) clockSaveFromHa();
  else clockSaveLater();
}

CpuSpeeds clockCpuSpeeds() {
  return { cpuOwnMhz(), CPU_TOP_MHZ };
}

void cpuSpeedFromSettings() {
  const Settings& settings = *storageSettings();
  setCpuSpeed(cpuSpeedToRun(clockCpuSpeeds(), settings.cpuMhz, settings.powerSaving != 0));
}

bool clockSettingsForm(const FormField* fields, uint8_t count, FlashText* error, bool fromHa) {
  bool format24 = clockIs24Hour();
  uint16_t changed = 0;
  if (!applySettingsForm(fields, count, storageSettings(), clockCpuSpeeds(), &format24, &changed, error)) return false;
  clockSettingsChanged(changed, format24, fromHa);
  return true;
}

bool clockHaForm(const FormField* fields, uint8_t count, FlashText* error) {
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

/** A command from Home Assistant, checked by the web UI's form readers. Home Assistant gets no error text. */
void clockHaCommand(const HaCommand& command) {
  FlashText error = nullptr;
  switch (command.kind) {
    case HA_COMMAND_TEXT: {
      char text[REMINDER_TEXT_SIZE];
      uint8_t minutes = 0;
      if (messageForm(command.text, nullptr, text, &minutes, &error)) clockShowMessage(text, minutes);
      break;
    }
    case HA_COMMAND_SETTING: {
      FormField field = { command.field, command.text };
      clockSettingsForm(&field, 1, &error, true);
      break;
    }
    case HA_COMMAND_STOP:
      stopAlarmFromHomeAssistant();
      break;
    default:
      break;
  }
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
  storageSaveView(view);
}

/** The clock part of GET /api/pins. */
void clockPinsView(PinsView* view) {
  view->modules = MATRIX_MODULES;
}
#endif
