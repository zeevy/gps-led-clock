/**
 * @file board_info.cpp
 * @brief The chip facts the System screen shows (see board_info.h)
 *
 * @license MIT
 */

#include "board_info.h"

#if HAS_WIFI

#include <math.h>

#if defined(ARDUINO_ARCH_ESP8266)
#include <cont.h>
#include <flash_hal.h>
#include <user_interface.h>
#else
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <soc/soc_caps.h>
#endif

#if defined(ARDUINO_ARCH_ESP8266)

static uint8_t resetView() {
  switch (ESP.getResetInfoPtr()->reason) {
    case REASON_DEFAULT_RST: return RESET_POWER_ON;
    case REASON_SOFT_RESTART: return RESET_RESTART;
    case REASON_EXCEPTION_RST: return RESET_PANIC;
    case REASON_WDT_RST:
    case REASON_SOFT_WDT_RST: return RESET_WATCHDOG;
    case REASON_DEEP_SLEEP_AWAKE: return RESET_DEEP_SLEEP;
    case REASON_EXT_SYS_RST: return RESET_PIN;
    default: return RESET_UNKNOWN;
  }
}

void boardFillSystem(SystemView* view) {
  // Read once: they do not change while the firmware runs
  static uint32_t appSize = 0;
  static uint32_t appSlot = 0;
  static uint16_t flashMhz = 0;
  static char core[16];
  if (appSize == 0) {
    appSize = ESP.getSketchSize();
    // The firmware runs from the first 1 MB of flash, from 0x1010 (the eagle.flash
    // linker scripts), and ends before the file system. 1044464 bytes on the D1 mini,
    // the same top PlatformIO shows after a build.
    uint32_t end = FS_start - 0x40200000;
    appSlot = (end < 0x100000 ? end : 0x100000) - 0x1010;
    flashMhz = ESP.getFlashChipSpeed() / 1000000;
    strlcpy(core, ESP.getCoreVersion().c_str(), sizeof(core));
  }
  view->chip = "ESP8266EX";
  view->revision = NO_REVISION;
  view->cores = 1;
  view->cpuMhz = ESP.getCpuFreqMHz();
  view->temperature = NAN;  // it has no sensor
  view->flashSize = ESP.getFlashChipRealSize();
  view->flashMhz = flashMhz;
  view->heapSize = -1;  // the core does not tell these two
  view->heapMin = -1;
  view->heapBlock = ESP.getMaxFreeBlockSize();
  // The loop runs on the core's own stack (cont), which is filled with a mark at the start.
  // getFreeContStack() counts the bytes the loop never reached.
  view->stackSize = CONT_STACKSIZE;
  view->stackMin = ESP.getFreeContStack();
  view->appSize = appSize;
  view->appSlot = appSlot;
  view->sdk = ESP.getSdkVersion();
  view->core = core;
  readMac(view->mac);
  view->reset = resetView();
}

#else

#if CONFIG_IDF_TARGET_ESP32
extern "C" uint8_t temprature_sens_read();  // in the core's libraries, with this spelling
#endif

static float chipTemperature() {
#if CONFIG_IDF_TARGET_ESP32
  // Read as the core's temperatureRead() does, in F. Chips without the sensor read 128.
  uint8_t raw = temprature_sens_read();
  return raw == 128 ? NAN : (raw - 32) / 1.8f;
#elif SOC_TEMP_SENSOR_SUPPORTED
  return temperatureRead();  // starts the sensor on the first call, NAN when that fails
#else
  return NAN;
#endif
}

static uint8_t resetView() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return RESET_POWER_ON;
    case ESP_RST_SW: return RESET_RESTART;
    case ESP_RST_PANIC:
    case ESP_RST_CPU_LOCKUP: return RESET_PANIC;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return RESET_WATCHDOG;
    case ESP_RST_BROWNOUT:
    case ESP_RST_PWR_GLITCH: return RESET_BROWNOUT;
    case ESP_RST_DEEPSLEEP: return RESET_DEEP_SLEEP;
    case ESP_RST_EXT: return RESET_PIN;
    case ESP_RST_USB: return RESET_USB;
    default: return RESET_UNKNOWN;
  }
}

void boardFillSystem(SystemView* view) {
  // Read once: they do not change while the firmware runs
  static bool known = false;
  static uint32_t appSize = 0;
  static uint32_t appSlot = 0;
  static uint16_t flashMhz = 0;
  if (!known) {
    known = true;
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (running) {
      appSlot = running->size;
      // Reads only the firmware's segment headers. getSketchSize() would read and hash
      // all of it, which holds the loop.
      const esp_partition_pos_t place = { running->address, running->size };
      esp_image_metadata_t image;
      if (esp_image_get_metadata(&place, &image) == ESP_OK) appSize = image.image_len;
    }
    flashMhz = ESP.getFlashChipSpeed() / 1000000;
  }
  view->chip = ESP.getChipModel();
  view->revision = ESP.getChipRevision();
  view->cores = ESP.getChipCores();
  view->cpuMhz = ESP.getCpuFreqMHz();
  view->temperature = chipTemperature();
  view->flashSize = ESP.getFlashChipSize();
  view->flashMhz = flashMhz;
  view->psramSize = ESP.getPsramSize();
  view->psramFree = ESP.getFreePsram();
  view->heapSize = ESP.getHeapSize();
  view->heapMin = ESP.getMinFreeHeap();
  view->heapBlock = ESP.getMaxAllocHeap();
  // The web page asks from the loop task, so nullptr is the loop's own stack
  view->stackSize = getArduinoLoopTaskStackSize();
  view->stackMin = uxTaskGetStackHighWaterMark(nullptr);
  view->appSize = appSize;
  view->appSlot = appSlot;
  view->sdk = ESP.getSdkVersion();
  view->core = ESP.getCoreVersion();
  readMac(view->mac);
  view->reset = resetView();
}

#endif

#endif
