#include "HalDeviceInfo.h"

#include <Arduino.h>
#include <BoardConfig.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <HalTiltSensor.h>

#ifndef SIMULATOR
#include <esp_heap_caps.h>
#include <esp_system.h>
#endif

namespace HalDeviceInfo {
namespace {
#ifndef SIMULATOR
Presence presence(bool configured, bool available) {
  return !configured ? Presence::Absent : available ? Presence::Available : Presence::Unavailable;
}
#endif
}  // namespace

Snapshot capture() {
  Snapshot info;
  info.device = BoardConfig::ACTIVE.name;
  info.uptimeSeconds = millis() / 1000;
  info.width = display.getDisplayWidth();
  info.height = display.getDisplayHeight();
  info.sdReady = Storage.ready();

#ifdef SIMULATOR
  info.simulated = true;
  info.sdmmc = FREEINK_SD_SDMMC;
  info.rtc = halClock.isAvailable() ? Presence::Simulated : Presence::Absent;
  info.imu = halTiltSensor.isAvailable() ? Presence::Simulated : Presence::Absent;
#else
  if (info.sdReady) info.sdBytes = Storage.totalBytes();  // No expensive FAT free-space scan.
  const auto& board = BoardConfig::ACTIVE;
  info.displayController = display.getControllerName();
  info.displayPanel = display.getPanelName();
  info.sdmmc = board.sdmmc.busWidth != 0;
  info.rtc = presence(board.sensors.rtcType != BoardConfig::RtcType::None, halClock.isAvailable());
  info.imu = presence(board.sensors.imuType != BoardConfig::ImuType::None, halTiltSensor.isAvailable());
  info.chip = ESP.getChipModel();
  info.chipRevision = ESP.getChipRevision();
  info.cores = ESP.getChipCores();
  info.cpuMHz = ESP.getCpuFreqMHz();
  info.flashBytes = ESP.getFlashChipSize();
  info.sdk = ESP.getSdkVersion();
  info.resetReason = static_cast<uint8_t>(esp_reset_reason());
  // 8-bit internal heap excludes PSRAM, unlike combined heap figures on S3.
  constexpr uint32_t internalCaps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  info.internalFree = heap_caps_get_free_size(internalCaps);
  info.internalMinimum = heap_caps_get_minimum_free_size(internalCaps);
  info.internalLargest = heap_caps_get_largest_free_block(internalCaps);
  info.psramTotal = ESP.getPsramSize();
#ifdef BOARD_HAS_PSRAM
  info.psram = presence(true, info.psramTotal != 0);
#else
  info.psram = presence(false, false);
#endif
  if (info.psramTotal) {
    info.psramFree = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    info.psramLargest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
#endif
  return info;
}
}  // namespace HalDeviceInfo
