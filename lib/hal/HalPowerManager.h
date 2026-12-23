#pragma once

#include <Arduino.h>
#include <BatteryMonitor.h>
#include <InputManager.h>
#include <Logging.h>
#include <Wire.h>
#include <freertos/semphr.h>

#include <cassert>

#include "HalGPIO.h"

class HalPowerManager;
extern HalPowerManager powerManager;  // Singleton

class HalPowerManager {
  int normalFreq = 0;  // MHz
  bool isLowPower = false;

  mutable int _batteryCachedPercent = 0;  // Last read battery percentage * 10 (0-1000); callers divide by 10 (ADC/X4
                                          // path only — I2C/X3 path stores 0-100 directly)
  mutable unsigned long _batteryLastPollMs = 0;  // Timestamp of last battery read in milliseconds
  mutable bool _batteryPollStarted = false;      // Zero percent and millis() == 0 are valid samples.

  uint32_t lockCount = 0;                 // Overlapping jobs keep full speed until the last lock ends.
  SemaphoreHandle_t modeMutex = nullptr;  // Protect access to lockCount and CPU mode

 public:
#if defined(BOARD_HAS_PSRAM)
  static constexpr int LOW_POWER_FREQ = 80;  // MHz
#else
  static constexpr int LOW_POWER_FREQ = 10;  // MHz
#endif
  static constexpr unsigned long IDLE_POWER_SAVING_MS = 1000;  // ms
  static constexpr unsigned long BATTERY_POLL_MS = 30000;      // ms

  void begin();

  // Control CPU frequency for power saving
  void setPowerSaving(bool enabled);

  // Setup wake up GPIO and enter deep sleep
  // Should be called inside main loop() to handle the lockCount
  // keepPowerLatched leaves the battery latch engaged so the RTC timer keeps running
  // through sleep (wall-clock time survives) at the cost of standby current. When
  // false, the latch is released and the board powers off completely, as the stock
  // firmware does.
  void startDeepSleep(HalGPIO& gpio, bool keepPowerLatched = false) const;
  using ChargerStatus = BatteryMonitor::Status;

  // Get battery percentage (range 0-100)
  uint16_t getBatteryPercentage() const;

  // RAII helper class to manage power saving locks
  // Usage: create an instance of Lock in a scope to disable power saving, for example when running a task that needs
  // full performance. Power saving is allowed again after the last Lock instance is destroyed.
  class Lock {
    friend class HalPowerManager;

   public:
    explicit Lock();
    ~Lock();

    // Non-copyable and non-movable
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
    Lock(Lock&&) = delete;
    Lock& operator=(Lock&&) = delete;
  };
};
