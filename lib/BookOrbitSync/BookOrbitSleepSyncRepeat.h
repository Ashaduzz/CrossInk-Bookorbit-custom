#pragma once

#include <cstddef>
#include <cstdint>

/**
 * Sync While Asleep (Settings > BookOrbit Sync): after a sleep sync the device wakes itself
 * every few hours, behind the sleep screen, to run the sleep sync again, so books added to
 * BookOrbit come down while the device lies asleep instead of waiting for the next time it
 * is put to sleep. Pure policy; main.cpp arms the timer (X4 Classic only, where the battery
 * latch stays held through deep sleep and the RTC timer keeps running).
 */
namespace BookOrbitSleepSyncRepeat {

// The choices the settings row cycles through, in hours; 0 is Off.
constexpr uint8_t OPTIONS[] = {0, 2, 4, 8, 12, 24};
constexpr size_t OPTION_COUNT = sizeof(OPTIONS) / sizeof(OPTIONS[0]);
constexpr uint8_t DEFAULT_HOURS = 4;
// Below this, with no charger, the device sleeps until it is woken: each repeat costs a
// Wi-Fi session, and the battery is better kept for reading.
constexpr uint16_t MIN_BATTERY_PERCENT = 20;

// A saved value that is not one of the choices reads as the default.
constexpr uint8_t sanitizeHours(const uint8_t hours) {
  for (const uint8_t option : OPTIONS) {
    if (option == hours) return hours;
  }
  return DEFAULT_HOURS;
}

// The choice after this one, wrapping from the last back to Off.
constexpr uint8_t nextHours(const uint8_t hours) {
  const uint8_t current = sanitizeHours(hours);
  for (size_t i = 0; i < OPTION_COUNT; i++) {
    if (OPTIONS[i] == current) return OPTIONS[(i + 1) % OPTION_COUNT];
  }
  return DEFAULT_HOURS;
}

// A sync that failed (no network answered, or the server did not) is tried again this soon,
// once: a router restarting or a server down for a moment should not cost the whole interval.
constexpr uint32_t RETRY_SECONDS = 15 * 60;

// The deep sleep timer in seconds; 0 when Off. isRetry: the sync just over was the early
// retry itself, so the next one waits the whole interval whatever became of it.
constexpr uint32_t intervalSeconds(const uint8_t hours, const bool failed, const bool isRetry) {
  const uint32_t interval = static_cast<uint32_t>(sanitizeHours(hours)) * 3600u;
  return interval != 0 && failed && !isRetry ? RETRY_SECONDS : interval;
}

// Whether the deep sleep that ends a sleep sync should wake for the next one.
constexpr bool shouldArm(const uint8_t hours, const uint16_t batteryPercent, const bool usbPowered) {
  return sanitizeHours(hours) != 0 && (usbPowered || batteryPercent >= MIN_BATTERY_PERCENT);
}

}  // namespace BookOrbitSleepSyncRepeat
