/**
 * @file Firmware.cpp
 * @brief The firmware upload and the trial (see Firmware.h)
 *
 * The trial follows the owner's tef668x project (MIT).
 *
 * @license MIT
 */

#include "Firmware.h"

#if HAS_WIFI

#include <FirmwareFile.h>

#if defined(ARDUINO_ARCH_ESP8266)
#include <Updater.h>
#else
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#endif

// Every build has its tag, so a clock can tell a file is for its board:
// "GPSCLK-FW:esp32s3:v1.2.0"
static const char TAG[] PROGMEM = FIRMWARE_TAG_START FIRMWARE_BOARD ":" FIRMWARE_VERSION;

static FirmwareCheck check;
static bool writing = false;
static const char* error = "";
static char errorText[96];

/** Ends the upload. @return status, with text in fwError() */
static uint16_t refuse(uint16_t status, const char* text) {
  fwAbort();
  error = text;
  return status;
}

/** Copies a fixed text out of flash into errorText */
static void copyError(const __FlashStringHelper* text) {
  strncpy_P(errorText, reinterpret_cast<PGM_P>(text), sizeof(errorText) - 1);
  errorText[sizeof(errorText) - 1] = '\0';
}

/** refuse() with a fixed text, which stays in flash until then */
static uint16_t refuse(uint16_t status, const __FlashStringHelper* text) {
  copyError(text);
  return refuse(status, errorText);
}

/** refuse() with a fixed text and the update library's own words after it */
static uint16_t refuseWithReason(uint16_t status, const __FlashStringHelper* text) {
  copyError(text);
  strlcat(errorText, ": ", sizeof(errorText));
#if defined(ARDUINO_ARCH_ESP8266)
  strlcat(errorText, Update.getErrorString().c_str(), sizeof(errorText));
#else
  strlcat(errorText, Update.errorString(), sizeof(errorText));
#endif
  return refuse(status, errorText);
}

const char* fwError() {
  return error;
}

static bool beginCheck(bool esp32) {
  char tag[sizeof(TAG)];
  memcpy_P(tag, TAG, sizeof(tag));  // with its end mark
  char want[FIRMWARE_TAG_MAX];
  if (firmwareTagBoardPart(tag, want, sizeof(want)) == 0) return false;
  check.begin(want, esp32);
  return true;
}

uint16_t fwWrite(const uint8_t* data, size_t length) {
  if (!writing) return refuse(500, F("No upload is running."));
  check.feed(data, length);
  FirmwareProblem problem = check.early();
  if (problem != FIRMWARE_OK) return refuse(400, firmwareProblemText(problem));
#if defined(ARDUINO_ARCH_ESP8266)
  // Update.begin() was given all the free space, so the file must stay below it.
  // Then the update never ends complete by itself, and fwAbort() can drop it.
  if (check.bytes() >= Update.size()) return refuse(413, F("The file is too big for this clock."));
#endif
  if (Update.write(const_cast<uint8_t*>(data), length) != length) return refuseWithReason(500, F("Writing failed"));
  return 0;
}

uint16_t fwFinish() {
  if (!writing) return refuse(400, F("No firmware file came."));
  FirmwareProblem problem = check.result();
  if (problem != FIRMWARE_OK) return refuse(400, firmwareProblemText(problem));
#if defined(ARDUINO_ARCH_ESP8266)
  bool ended = Update.end(true);  // true: the file is shorter than the space it was given
#else
  bool ended = Update.end();      // also checks the image before the board starts from it
#endif
  writing = false;
  if (!ended) return refuseWithReason(500, F("The firmware was not taken"));
  error = "";
  return 0;
}

void fwAbort() {
  if (!writing) return;
  writing = false;
#if defined(ARDUINO_ARCH_ESP8266)
  Update.end(false);  // it never ends complete (see fwWrite), so this only drops it
#else
  Update.abort();
#endif
}

#if defined(ARDUINO_ARCH_ESP8266)

// The ESP8266 writes the new firmware into the free space after the running one,
// less one sector, as the core's own update server does
static uint32_t uploadMax() {
  static uint32_t max = 0;
  if (max == 0) max = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
  return max;
}

void fwBegin() {}

void fwUpdate(uint32_t, bool) {}

bool fwOnTrial() {
  return false;
}

void fwFillSystem(SystemView* view) {
  view->slot = nullptr;
  view->trial = false;
  view->rolledBack = false;
  view->updateMax = uploadMax();
}

uint16_t fwStart(long) {
  fwAbort();
  if (!beginCheck(false)) return refuse(500, F("This build has no board tag."));
  if (!Update.begin(uploadMax(), U_FLASH)) return refuseWithReason(500, F("The update did not start"));
  writing = true;
  return 0;
}

#else

// The loop decides first. This timer runs outside it, so a firmware that hangs
// still restarts, and the old one comes back.
static const uint32_t BACKSTOP_MS = FIRMWARE_TRIAL_MS + 30 * 1000UL;

static FirmwareTrial trial;
static esp_timer_handle_t backstop = nullptr;

// The core would mark a new firmware good as it starts. fwUpdate() does it instead.
extern "C" bool verifyRollbackLater() {
  return true;
}

static void giveUp(void*) {
  // Still on trial: the bootloader starts the old firmware
  esp_restart();
}

void fwBegin() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  bool pending = running != nullptr && esp_ota_get_state_partition(running, &state) == ESP_OK &&
                 state == ESP_OTA_IMG_PENDING_VERIFY;
  trial.begin(pending, millis());
  if (!pending) return;
  esp_timer_create_args_t args = {};
  args.callback = giveUp;
  args.dispatch_method = ESP_TIMER_TASK;
  args.name = "fw trial";
  if (esp_timer_create(&args, &backstop) == ESP_OK) {
    esp_timer_start_once(backstop, (uint64_t)BACKSTOP_MS * 1000ULL);
  } else {
    backstop = nullptr;
  }
}

void fwUpdate(uint32_t nowMs, bool online) {
  switch (trial.update(nowMs, online)) {
    case TRIAL_KEEP:
      // A mark that fails is tried again at the next update, until the time is up
      if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) break;
      trial.kept();
      if (backstop != nullptr) {
        esp_timer_stop(backstop);
        esp_timer_delete(backstop);
        backstop = nullptr;
      }
      break;
    case TRIAL_GIVE_UP:
      esp_restart();  // still on trial: the bootloader starts the old firmware
      break;
    default:
      break;
  }
}

bool fwOnTrial() {
  return trial.onTrial();
}

void fwFillSystem(SystemView* view) {
  static const esp_partition_t* running = esp_ota_get_running_partition();
  static const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  view->slot = running != nullptr ? running->label : nullptr;
  view->trial = trial.onTrial();
  // The bootloader marks the slot of a firmware that did not prove itself as invalid,
  // until the next upload starts writing there
  view->rolledBack = esp_ota_get_last_invalid_partition() != nullptr;
  view->updateMax = next != nullptr ? next->size : 0;
}

uint16_t fwStart(long length) {
  fwAbort();
  // The update library writes the other slot. On trial that holds the old firmware.
  if (trial.onTrial()) {
    return refuse(409, "The new firmware is still on trial. Try again once it is kept, 10 seconds after it joins the Wi-Fi.");
  }
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  if (length == 0) return refuse(411, "Send the file with its length.");
  if (!firmwareFits(length, next != nullptr ? next->size : 0)) return refuse(413, "The file is too big for this clock.");
  if (!beginCheck(true)) return refuse(500, "This build has no board tag.");
  if (!Update.begin(length, U_FLASH)) return refuseWithReason(500, F("The update did not start"));
  writing = true;
  return 0;
}

#endif

#endif
