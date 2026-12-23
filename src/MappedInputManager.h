#pragma once

#include <HalGPIO.h>

#include <array>
#include <atomic>
#include <cstddef>

#include "util/ReleaseSuppression.h"

class GfxRenderer;

class MappedInputManager {
 public:
  enum class Button { Back, Confirm, Left, Right, Up, Down, Power, PageBack, PageForward };
  static constexpr size_t BUTTON_COUNT = static_cast<size_t>(Button::PageForward) + 1;
  struct Labels {
    const char* btn1;
    const char* btn2;
    const char* btn3;
    const char* btn4;
  };

  // A label can be passed as plain text or as a localized arrow fragment plus
  // text. The fragment may appear before or after the text, depending on the
  // locale and the direction of the label.
  struct Label {
    enum class Placement { None, Prefix, Suffix };

    // cppcheck-suppress noExplicitConstructor
    constexpr Label(const char* text = nullptr) : text(text) {}
    constexpr Label(const Placement placement, const char* arrow, const char* text)
        : placement(placement), arrow(arrow), text(text) {}

    static constexpr Label withPrefix(const char* arrow, const char* text) {
      return Label(Placement::Prefix, arrow, text);
    }
    static constexpr Label withSuffix(const char* arrow, const char* text) {
      return Label(Placement::Suffix, arrow, text);
    }

    Placement placement = Placement::None;
    const char* arrow = nullptr;
    const char* text = nullptr;
  };

  explicit MappedInputManager(HalGPIO& gpio, const GfxRenderer& renderer) : gpio(gpio), renderer(renderer) {}

  // Enable/disable reader-specific front button mapping.
  // Call with true in reader activity onEnter(), false in onExit().
  void setReaderMode(bool enabled) { readerMode = enabled; }
  // Menus follow the screen rotation independently of reader page-turn preferences.
  // Publish while holding RenderLock, before drawing can temporarily rotate the renderer.
  void setMenuMode(bool enabled);
  bool isMenuMode() const { return navigationContext.load(std::memory_order_relaxed) & MENU_MODE; }
  void setPowerAsConfirmInReaderMode(bool enabled) { powerAsConfirmInReaderMode = enabled; }

  void update() const;
  void suppressNextBackRelease() { releaseSuppression.suppressBack(); }
  void suppressNextConfirmRelease() { releaseSuppression.suppressConfirm(); }
  void suppressNextPowerRelease() { releaseSuppression.suppressPower(); }
  void suppressNextSideRelease(Button button);
  void suppressNextFrontRelease(Button button);
  void suppressNextPowerConfirmRelease() { releaseSuppression.suppressPowerConfirm(); }
  bool isPowerReleaseSuppressed() const { return releaseSuppression.isPowerReleaseSuppressed(); }
  bool wasPressed(Button button) const;
  bool wasReleased(Button button) const;
  void injectRelease(Button button) const { injectedReleases[static_cast<size_t>(button)] = true; }
  bool hasInjectedRelease(Button button) const { return injectedReleases[static_cast<size_t>(button)]; }
  void clearInjectedReleases() const { injectedReleases.fill(false); }
  bool isPressed(Button button) const;
  // Physical state is intentionally independent of release suppression. Use it
  // when a destination activity must consume the release of the button that
  // opened it.
  bool isPhysicalPressed(Button button) const;
  const GfxRenderer& getRenderer() const { return renderer; }
  // Directions for tabbed menus, derived from the physical button layout.
  Button menuButton(Button direction) const;
  // Upper increases on vertical layouts; right increases on horizontal layouts.
  Button sliderIncreaseButton() const;
  Button sliderDecreaseButton() const { return sliderIncreaseButton() == Button::Up ? Button::Down : Button::Up; }
  // Non-consuming: queued edges, held keys, or input in this frame.
  bool hasPendingActivity() const;
  bool wasAnyPressed() const;
  bool wasAnyReleased() const;
  unsigned long getHeldTime() const;
  uint32_t buttonSampleTime() const;
  // True when the current navigation context swaps the logical front navigation buttons.
  bool isFrontNavButtonSwapActive() const;
  Label withBackArrow(const char* text) const;
  Label withPreviousPageArrow(const char* text) const;
  Label withNextPageArrow(const char* text) const;
  const char* resolveLabel(Label label) const;
  Labels mapLabels(Label back, Label confirm, Label previous, Label next) const;
  // Returns the raw front button index that was pressed this frame (or -1 if none).
  int getPressedFrontButton() const;
  // Returns the raw front button index that was released this frame (or -1 if none).
  int getReleasedFrontButton() const;
  bool isFrontButtonPressed(uint8_t buttonIndex) const;

#ifdef SIMULATOR
  void simulatorInjectPress(Button button);
  void simulatorInjectRelease(Button button);
  void simulatorClearInputFrame();
#endif

 private:
  HalGPIO& gpio;
  const GfxRenderer& renderer;
  bool readerMode = false;
  static constexpr uint8_t MENU_MODE = 4;
  // One atomic snapshot keeps the input context and its stable screen rotation together.
  std::atomic<uint8_t> navigationContext{0};
  uint8_t menuOrientation() const { return navigationContext.load(std::memory_order_relaxed) & (MENU_MODE - 1); }
  bool powerAsConfirmInReaderMode = false;
  mutable ReleaseSuppression releaseSuppression;
  mutable uint8_t suppressedFrontReleases = 0;
#ifdef SIMULATOR
  mutable uint8_t suppressedSimulatedFrontReleases = 0;
#endif
  mutable bool suppressPhysicalUpRelease = false;
  mutable bool suppressPhysicalDownRelease = false;
  static constexpr size_t LABEL_BUFFER_SIZE = 128;
  mutable std::array<std::array<char, LABEL_BUFFER_SIZE>, 4> labelBuffers{};
  // One-frame synthetic releases let a chord route through the existing
  // activity navigation path without allocating an event object.
  mutable std::array<bool, BUTTON_COUNT> injectedReleases{};
#ifdef SIMULATOR
  std::array<bool, BUTTON_COUNT> simulatorPressed{};
  std::array<bool, BUTTON_COUNT> simulatorReleased{};
  std::array<bool, BUTTON_COUNT> simulatorHeld{};
  std::array<unsigned long, BUTTON_COUNT> simulatorPressStart{};
  std::array<unsigned long, BUTTON_COUNT> simulatorReleasedHeldTime{};
#endif

  bool mapButton(Button button, bool (HalGPIO::*fn)(uint8_t) const) const;
  bool wasPhysicallyReleased(Button button) const;
  void expireReleaseSuppressions() const;
  uint8_t mappedSideButtonFor(Button button) const;
  uint8_t mappedFrontButtonFor(Button button) const;
  bool shouldUsePowerAsConfirmFallback() const;
  bool shouldMirrorPowerAsConfirmHold() const;
};
