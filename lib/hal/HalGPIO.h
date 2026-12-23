#pragma once

#include <Arduino.h>
#include <InputManager.h>

#include "ButtonInputBuffer.h"

// Display SPI pins (custom pins for XteinkX4, not hardware SPI defaults)
#define EPD_SCLK 8   // SPI Clock
#define EPD_MOSI 10  // SPI MOSI (Master Out Slave In)
#define EPD_CS 21    // Chip Select
#define EPD_DC 4     // Data/Command
#define EPD_RST 5    // Reset
#define EPD_BUSY 6   // Busy

#define SPI_MISO 7  // SPI MISO, shared between SD card and display (Master In Slave Out)

#define BAT_GPIO0 0  // Battery voltage

#define UART0_RXD 20  // Used for USB connection detection

class HalGPIO {
#if CROSSPOINT_EMULATED == 0
  InputManager inputMgr;
  ButtonInputBuffer::Frame buttonFrame;
#endif

  bool lastUsbConnected = false;
  bool usbStateChanged = false;
  bool usbStateSampled = false;
  unsigned long lastUsbPollMs = 0;

 public:
  HalGPIO() = default;

  // Start button GPIO and setup SPI for screen and SD card
  void begin();

  // Button input methods
  void update();
  void startButtonCapture();
  void stopButtonCapture();
  bool prepareForDeepSleep();
  bool hasToggleSwitch() const;
  bool isToggleSwitchOn() const;
  uint32_t buttonSampleTime() const;
  bool hasPendingButtonInput() const;
  // Returns early on a hardware input edge; retains timed polling as fallback.
  bool waitForInput(uint32_t timeoutMs);
  bool isPressed(uint8_t buttonIndex) const;
  bool wasPressed(uint8_t buttonIndex) const;
  bool wasAnyPressed() const;
  bool wasReleased(uint8_t buttonIndex) const;
  bool wasAnyReleased() const;
  unsigned long getHeldTime() const;
  unsigned long getPowerButtonHeldTime() const;
  void setSharedConfirmPowerShortPressEmitsPower(bool enabled);

  // Verify the physical power button through debounce, then require a long
  // hold when the saved shortcut does not permit short-press wake.
  // Returns true if verification succeeded, false if device should return to sleep.
  // Should only be called when wakeup reason is PowerButton.
  bool verifyPowerButtonWakeup(bool shortPressWakes, uint16_t longHoldMs);

  // Current electrical level of the power button, outside update()'s debounce and
  // edge tracking. It only reads a GPIO register, so a task other than the main
  // loop may poll it. False on boards without a power-button GPIO.
  bool isPowerButtonPhysicallyPressed() const;

  // Check if USB is connected
  bool isUsbConnected() const;

  // Return the latest loop-owned sample. Before the first update(), fall back
  // to a direct probe so setup-time callers still report external power.
  bool isUsbConnectedCached() const;

  // Returns true once per edge (plug or unplug) since the last update()
  bool wasUsbStateChanged() const;

  enum class WakeupReason { PowerButton, AfterFlash, AfterUSBPower, Other };

  WakeupReason getWakeupReason() const;

  // Button indices
  static constexpr uint8_t BTN_BACK = 0;
  static constexpr uint8_t BTN_CONFIRM = 1;
  static constexpr uint8_t BTN_LEFT = 2;
  static constexpr uint8_t BTN_RIGHT = 3;
  static constexpr uint8_t BTN_UP = 4;
  static constexpr uint8_t BTN_DOWN = 5;
  static constexpr uint8_t BTN_POWER = 6;
};

extern HalGPIO gpio;
