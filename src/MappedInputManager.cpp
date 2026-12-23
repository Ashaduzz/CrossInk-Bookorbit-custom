#include "MappedInputManager.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "CrossPointSettings.h"
#include "GlobalActions.h"
#include "components/UITheme.h"

namespace {
using ButtonIndex = uint8_t;
constexpr ButtonIndex kNoButton = UINT8_MAX;
constexpr float LEFT_EDGE_BACK_GESTURE_FRAC_X = 0.25f;
constexpr float BOTTOM_EDGE_HOME_GESTURE_FRAC_Y = 0.06f;
constexpr float READER_BOTTOM_EDGE_HOME_GESTURE_FRAC_Y = 0.12f;
constexpr float TOP_EDGE_MENU_GESTURE_FRAC_Y = 0.14f;
constexpr unsigned long TOUCH_HELD_OVERRIDE_WINDOW_MS = 250;

struct SideLayoutMap {
  ButtonIndex pageBackPrimary;
  ButtonIndex pageBackSecondary;
  ButtonIndex pageForwardPrimary;
  ButtonIndex pageForwardSecondary;
};

bool shouldSwapMenuFrontButtons(const GfxRenderer::Orientation orientation) {
  return orientation == GfxRenderer::LandscapeCounterClockwise || orientation == GfxRenderer::PortraitInverted;
}

bool shouldSwapReaderSideButtons(const bool readerMode) {
  return readerMode && SETTINGS.sideButtonOrientationAware && SETTINGS.orientation != CrossPointSettings::PORTRAIT;
}

bool shouldSwapReaderFrontNavButtons(const CrossPointSettings::FRONT_BUTTON_ORIENTATION_AWARE orientationMode) {
  if (orientationMode == CrossPointSettings::FRONT_ORIENTATION_AWARE_OFF) {
    return false;
  }
  return SETTINGS.orientation == CrossPointSettings::LANDSCAPE_CW ||
         SETTINGS.orientation == CrossPointSettings::LANDSCAPE_CCW ||
         (orientationMode == CrossPointSettings::FRONT_ORIENTATION_AWARE_NAV_BUTTONS &&
          SETTINGS.orientation == CrossPointSettings::INVERTED);
}

ButtonIndex invertFrontButtonPosition(const ButtonIndex button) {
  switch (button) {
    case HalGPIO::BTN_BACK:
      return HalGPIO::BTN_RIGHT;
    case HalGPIO::BTN_CONFIRM:
      return HalGPIO::BTN_LEFT;
    case HalGPIO::BTN_LEFT:
      return HalGPIO::BTN_CONFIRM;
    case HalGPIO::BTN_RIGHT:
      return HalGPIO::BTN_BACK;
    default:
      return button;
  }
}

ButtonIndex mapFrontButtonForReaderOrientation(const ButtonIndex button, const ButtonIndex leftButton,
                                               const ButtonIndex rightButton, const bool readerMode) {
  if (!readerMode) {
    return button;
  }

  const auto orientationMode =
      static_cast<CrossPointSettings::FRONT_BUTTON_ORIENTATION_AWARE>(SETTINGS.frontButtonOrientationAware);

  if (orientationMode == CrossPointSettings::FRONT_ORIENTATION_AWARE_ALL_BUTTONS &&
      SETTINGS.orientation == CrossPointSettings::INVERTED) {
    return invertFrontButtonPosition(button);
  }

  if (shouldSwapReaderFrontNavButtons(orientationMode)) {
    if (button == leftButton) {
      return rightButton;
    }
    if (button == rightButton) {
      return leftButton;
    }
  }

  return button;
}

ButtonIndex mapSideButtonForReaderOrientation(const ButtonIndex button, const bool readerMode) {
  if (!shouldSwapReaderSideButtons(readerMode)) {
    return button;
  }
  if (button == HalGPIO::BTN_UP) {
    return HalGPIO::BTN_DOWN;
  }
  if (button == HalGPIO::BTN_DOWN) {
    return HalGPIO::BTN_UP;
  }
  return button;
}

#ifdef SIMULATOR
size_t buttonIndex(MappedInputManager::Button button) { return static_cast<size_t>(button); }
#endif

}  // namespace

void MappedInputManager::setMenuMode(const bool enabled) {
  navigationContext.store(static_cast<uint8_t>(renderer.getOrientation()) | (enabled ? MENU_MODE : 0),
                          std::memory_order_relaxed);
}

void MappedInputManager::update() const {
  gpio.update();
  expireReleaseSuppressions();
  for (const auto button : {HalGPIO::BTN_BACK, HalGPIO::BTN_CONFIRM, HalGPIO::BTN_LEFT, HalGPIO::BTN_RIGHT}) {
    if (!gpio.isPressed(button) && !gpio.wasReleased(button)) suppressedFrontReleases &= ~(1u << button);
  }
  if (!gpio.isPressed(HalGPIO::BTN_UP) && !gpio.wasReleased(HalGPIO::BTN_UP)) suppressPhysicalUpRelease = false;
  if (!gpio.isPressed(HalGPIO::BTN_DOWN) && !gpio.wasReleased(HalGPIO::BTN_DOWN)) suppressPhysicalDownRelease = false;
}

void MappedInputManager::suppressNextFrontRelease(const Button button) {
  const auto physical = mappedFrontButtonFor(button);
  if (physical != kNoButton) suppressedFrontReleases |= 1u << physical;
#ifdef SIMULATOR
  if (simulatorHeld[buttonIndex(button)] || simulatorReleased[buttonIndex(button)])
    suppressedSimulatedFrontReleases |= 1u << static_cast<uint8_t>(button);
#endif
}

void MappedInputManager::suppressNextSideRelease(const Button button) {
  const ButtonIndex physical = mappedSideButtonFor(button);
  if (physical == HalGPIO::BTN_UP)
    suppressPhysicalUpRelease = true;
  else
    suppressPhysicalDownRelease = true;
}

bool MappedInputManager::wasPhysicallyReleased(const Button button) const {
#ifdef SIMULATOR
  if (simulatorReleased[buttonIndex(button)]) {
    return true;
  }
#endif
  return mapButton(button, &HalGPIO::wasReleased);
}

void MappedInputManager::expireReleaseSuppressions() const {
  ReleaseSuppression::FrameState state;
  state.backHeld = isPhysicalPressed(Button::Back);
  state.backReleased = wasPhysicallyReleased(Button::Back);
  state.confirmHeld = isPhysicalPressed(Button::Confirm);
  state.confirmReleased = wasPhysicallyReleased(Button::Confirm);
  state.powerHeld = isPhysicalPressed(Button::Power);
  state.powerReleased = wasPhysicallyReleased(Button::Power);
  releaseSuppression.expireAfterReleaseFrame(state);
}

MappedInputManager::Button MappedInputManager::menuButton(const Button direction) const {
  // Keep the front pair's Up/Down role on opposite-edge devices when rotated.
  switch (direction) {
    case Button::Left:
      return Button::Up;
    case Button::Right:
      return Button::Down;
    case Button::Up:
      return Button::Left;
    case Button::Down:
      return Button::Right;
    default:
      return direction;
  }
}

MappedInputManager::Button MappedInputManager::sliderIncreaseButton() const {
  const auto orientation = static_cast<GfxRenderer::Orientation>(menuOrientation());
  const bool landscape =
      orientation == GfxRenderer::LandscapeClockwise || orientation == GfxRenderer::LandscapeCounterClockwise;
  return landscape ? Button::Up : Button::Down;
}

uint8_t MappedInputManager::mappedSideButtonFor(const Button button) const {
  const ButtonIndex physical = button == Button::Up ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN;
  const uint8_t context = navigationContext.load(std::memory_order_relaxed);
  if (!(context & MENU_MODE)) return mapSideButtonForReaderOrientation(physical, readerMode);
  const auto orientation = static_cast<GfxRenderer::Orientation>(context & (MENU_MODE - 1));
  const bool swap =
      orientation == GfxRenderer::PortraitInverted || orientation == (GfxRenderer::LandscapeCounterClockwise);
  return swap ? (button == Button::Up ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP) : physical;
}

bool MappedInputManager::mapButton(const Button button, bool (HalGPIO::*fn)(uint8_t) const) const {
  const ButtonIndex up = mapSideButtonForReaderOrientation(HalGPIO::BTN_UP, readerMode);
  const ButtonIndex down = mapSideButtonForReaderOrientation(HalGPIO::BTN_DOWN, readerMode);
  const SideLayoutMap side = {
      SETTINGS.sideButtonUpShort == CrossPointSettings::PREVIOUS_PAGE ? up : kNoButton,
      SETTINGS.sideButtonDownShort == CrossPointSettings::PREVIOUS_PAGE ? down : kNoButton,
      SETTINGS.sideButtonUpShort == CrossPointSettings::PAGE_TURN ? up : kNoButton,
      SETTINGS.sideButtonDownShort == CrossPointSettings::PAGE_TURN ? down : kNoButton,
  };
  const auto sideEvent = [&](const ButtonIndex physical) {
    if (physical == kNoButton) return false;
    if (fn == &HalGPIO::wasReleased && ((physical == HalGPIO::BTN_UP && suppressPhysicalUpRelease) ||
                                        (physical == HalGPIO::BTN_DOWN && suppressPhysicalDownRelease)))
      return false;
    return (gpio.*fn)(physical);
  };

  const ButtonIndex frontButton = mappedFrontButtonFor(button);

  switch (button) {
    case Button::Back:
    case Button::Confirm:
    case Button::Left:
    case Button::Right:
      return frontButton != kNoButton && !(suppressedFrontReleases & (1u << frontButton)) && (gpio.*fn)(frontButton);
    case Button::Up:
      // Menu directions follow physical placement; page turns retain the reader preference.
      return sideEvent(mappedSideButtonFor(Button::Up));
    case Button::Down:
      return sideEvent(mappedSideButtonFor(Button::Down));
    case Button::Power:
      // Power button bypasses remapping.
      return (gpio.*fn)(HalGPIO::BTN_POWER);
    case Button::PageBack:
      // Reader page navigation uses side buttons and can be swapped via settings.
      return sideEvent(side.pageBackPrimary) || sideEvent(side.pageBackSecondary);
    case Button::PageForward:
      // Reader page navigation uses side buttons and can be swapped via settings.
      return sideEvent(side.pageForwardPrimary) || sideEvent(side.pageForwardSecondary);
  }

  return false;
}

uint8_t MappedInputManager::mappedFrontButtonFor(const Button button) const {
  const bool useReaderMapping = readerMode && SETTINGS.readerFrontButtonsEnabled;
  const ButtonIndex btnBack = useReaderMapping ? SETTINGS.readerFrontButtonBack : SETTINGS.frontButtonBack;
  const ButtonIndex btnConfirm = useReaderMapping ? SETTINGS.readerFrontButtonConfirm : SETTINGS.frontButtonConfirm;
  const ButtonIndex btnLeft = useReaderMapping ? SETTINGS.readerFrontButtonLeft : SETTINGS.frontButtonLeft;
  const ButtonIndex btnRight = useReaderMapping ? SETTINGS.readerFrontButtonRight : SETTINGS.frontButtonRight;
  // In CCW landscape the right end of the front row is the upper end.
  // In inverted portrait it is the left end. Keep Back/Confirm in their configured slots.
  const uint8_t context = navigationContext.load(std::memory_order_relaxed);
  if (context & MENU_MODE) {
    const bool swap = shouldSwapMenuFrontButtons(static_cast<GfxRenderer::Orientation>(context & (MENU_MODE - 1)));
    switch (button) {
      case Button::Back:
        return btnBack;
      case Button::Confirm:
        return btnConfirm;
      case Button::Left:
        return swap ? btnRight : btnLeft;
      case Button::Right:
        return swap ? btnLeft : btnRight;
      default:
        return kNoButton;
    }
  }
  const ButtonIndex mappedBack = mapFrontButtonForReaderOrientation(btnBack, btnLeft, btnRight, readerMode);
  const ButtonIndex mappedConfirm = mapFrontButtonForReaderOrientation(btnConfirm, btnLeft, btnRight, readerMode);
  const ButtonIndex mappedLeft = mapFrontButtonForReaderOrientation(btnLeft, btnLeft, btnRight, readerMode);
  const ButtonIndex mappedRight = mapFrontButtonForReaderOrientation(btnRight, btnLeft, btnRight, readerMode);

  switch (button) {
    case Button::Back:
      return mappedBack;
    case Button::Confirm:
      return mappedConfirm;
    case Button::Left:
      return mappedLeft;
    case Button::Right:
      return mappedRight;
    default:
      return kNoButton;
  }
}

bool MappedInputManager::shouldUsePowerAsConfirmFallback() const { return !readerMode || powerAsConfirmInReaderMode; }

bool MappedInputManager::isFrontNavButtonSwapActive() const {
  const uint8_t context = navigationContext.load(std::memory_order_relaxed);
  if (context & MENU_MODE) {
    return shouldSwapMenuFrontButtons(static_cast<GfxRenderer::Orientation>(context & (MENU_MODE - 1)));
  }
  return readerMode && shouldSwapReaderFrontNavButtons(static_cast<CrossPointSettings::FRONT_BUTTON_ORIENTATION_AWARE>(
                           SETTINGS.frontButtonOrientationAware));
}

bool MappedInputManager::shouldMirrorPowerAsConfirmHold() const {
  return shouldUsePowerAsConfirmFallback() &&
         !isPowerButtonActionAvailableOutsideReader(static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.longPwrBtn));
}

bool MappedInputManager::wasPressed(const Button button) const {
#ifdef SIMULATOR
  if (simulatorPressed[buttonIndex(button)]) {
    return true;
  }
#endif

  if (button == Button::Confirm) {
    if (mapButton(button, &HalGPIO::wasPressed)) {
      return true;
    }

    if (releaseSuppression.isPowerReleaseSuppressed()) return false;

    if (powerAsConfirmInReaderMode && gpio.wasPressed(HalGPIO::BTN_POWER)) {
      // The active reader popup owns this Power press. Keep its configured
      // short/long action from firing after the popup confirms on press.
      releaseSuppression.suppressPower();
      return true;
    }

    return shouldUsePowerAsConfirmFallback() &&
           !isPowerButtonActionAvailableOutsideReader(
               static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.shortPwrBtn)) &&
           gpio.wasPressed(HalGPIO::BTN_POWER);
  }

  return mapButton(button, &HalGPIO::wasPressed);
}

bool MappedInputManager::wasReleased(const Button button) const {
  if (injectedReleases[static_cast<size_t>(button)]) {
    return true;
  }
#ifdef SIMULATOR
  const bool simulatedRelease = simulatorReleased[buttonIndex(button)];
  if (suppressedSimulatedFrontReleases & (1u << static_cast<uint8_t>(button))) return false;
#else
  constexpr bool simulatedRelease = false;
#endif

  if (button == Button::Back) {
    if (!simulatedRelease && !mapButton(button, &HalGPIO::wasReleased)) {
      return false;
    }

    if (releaseSuppression.consumeBackRelease()) {
      return false;
    }

    return true;
  }

  if (button == Button::Confirm) {
    if (simulatedRelease || mapButton(button, &HalGPIO::wasReleased)) {
      if (releaseSuppression.consumeConfirmRelease()) {
        return false;
      }
      return true;
    }

    if (!shouldUsePowerAsConfirmFallback() || !gpio.wasReleased(HalGPIO::BTN_POWER)) {
      return false;
    }

    if (releaseSuppression.consumeConfirmRelease()) {
      return false;
    }

    if (releaseSuppression.consumePowerConfirmRelease()) {
      return false;
    }

    const bool longPress = gpio.getHeldTime() >= SETTINGS.getPowerButtonLongPressDuration();
    const auto action = longPress ? static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.longPwrBtn)
                                  : static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.shortPwrBtn);
    return !isPowerButtonActionAvailableOutsideReader(action);
  }

  if (button == Button::Power) {
    const bool released = simulatedRelease || mapButton(button, &HalGPIO::wasReleased);
    if (!released) {
      // A release edge stays visible for one full input loop. Once that loop
      // has passed, drop a stale suppression before the next Power press.
      return false;
    }

    // InputManager exposes the same release edge to every caller in this
    // loop. Keep the suppression set until the edge expires so the global
    // shortcut dispatcher cannot consume it first and leave the reader's
    // later handler to run the configured short-Power action.
    if (releaseSuppression.consumePowerRelease()) {
      return false;
    }

    return true;
  }

#ifdef SIMULATOR
  if (simulatedRelease && (button == Button::Up || button == Button::Down)) {
    const ButtonIndex physical = mappedSideButtonFor(button);
    if ((physical == HalGPIO::BTN_UP && suppressPhysicalUpRelease) ||
        (physical == HalGPIO::BTN_DOWN && suppressPhysicalDownRelease))
      return false;
  }
#endif

  return simulatedRelease || mapButton(button, &HalGPIO::wasReleased);
}

bool MappedInputManager::isPressed(const Button button) const {
#ifdef SIMULATOR
  if (suppressedSimulatedFrontReleases & (1u << static_cast<uint8_t>(button))) return false;
#endif
  if (button == Button::Power && releaseSuppression.isPowerReleaseSuppressed()) {
    return false;
  }

#ifdef SIMULATOR
  if (simulatorHeld[buttonIndex(button)]) {
    return true;
  }
#endif

  if (button == Button::Confirm) {
    if (mapButton(button, &HalGPIO::isPressed)) {
      return true;
    }

    if (releaseSuppression.isPowerReleaseSuppressed() || !shouldMirrorPowerAsConfirmHold() ||
        !gpio.isPressed(HalGPIO::BTN_POWER)) {
      return false;
    }

    return !isPowerButtonActionAvailableOutsideReader(
               static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.shortPwrBtn)) ||
           gpio.getHeldTime() >= SETTINGS.getPowerButtonLongPressDuration();
  }

  return mapButton(button, &HalGPIO::isPressed);
}

bool MappedInputManager::isPhysicalPressed(const Button button) const {
#ifdef SIMULATOR
  if (simulatorHeld[buttonIndex(button)]) {
    return true;
  }
#endif
  return mapButton(button, &HalGPIO::isPressed);
}

bool MappedInputManager::hasPendingActivity() const {
#ifndef SIMULATOR
  if (gpio.hasPendingButtonInput()) return true;
#else
  for (size_t i = 0; i < BUTTON_COUNT; ++i) {
    if (simulatorPressed[i] || simulatorReleased[i]) return true;
  }
#endif
  // Avoid mapped tap/release helpers: they can consume gesture suppression.
  if (gpio.wasAnyPressed() || gpio.wasAnyReleased()) return true;
  for (size_t i = 0; i < BUTTON_COUNT; ++i) {
    if (isPhysicalPressed(static_cast<Button>(i)) || injectedReleases[i]) return true;
  }
  return false;
}

bool MappedInputManager::wasAnyPressed() const {
#ifdef SIMULATOR
  if (std::any_of(simulatorPressed.begin(), simulatorPressed.end(), [](bool pressed) { return pressed; })) {
    return true;
  }
#endif
  return gpio.wasAnyPressed();
}

bool MappedInputManager::wasAnyReleased() const {
#ifdef SIMULATOR
  if (std::any_of(simulatorReleased.begin(), simulatorReleased.end(), [](bool released) { return released; })) {
    return true;
  }
#endif
  return gpio.wasAnyReleased();
}

uint32_t MappedInputManager::buttonSampleTime() const {
#ifdef SIMULATOR
  return millis();
#else
  return gpio.buttonSampleTime();
#endif
}

unsigned long MappedInputManager::getHeldTime() const {
  unsigned long heldTime = gpio.getHeldTime();
#ifdef SIMULATOR
  const unsigned long now = millis();
  for (size_t i = 0; i < BUTTON_COUNT; i++) {
    if (simulatorHeld[i] && simulatorPressStart[i] > 0) {
      heldTime = std::max(heldTime, now - simulatorPressStart[i]);
    } else if (simulatorReleased[i]) {
      // Match InputManager: the release frame still reports how long the
      // button was held, so long-press releases are not read as short taps.
      heldTime = std::max(heldTime, simulatorReleasedHeldTime[i]);
    }
  }
#endif
  return heldTime;
}

namespace {

bool isRightToLeftUiLanguage() { return I18N.isRightToLeft(); }

}  // namespace

MappedInputManager::Label MappedInputManager::withBackArrow(const char* text) const {
  if (isRightToLeftUiLanguage()) return Label::withSuffix(tr(STR_ARROW_RIGHT), text);
  return Label::withPrefix(tr(STR_ARROW_LEFT), text);
}

MappedInputManager::Label MappedInputManager::withPreviousPageArrow(const char* text) const {
  if (isRightToLeftUiLanguage()) return Label(text);
  return Label::withPrefix(tr(STR_ARROW_LEFT), text);
}

MappedInputManager::Label MappedInputManager::withNextPageArrow(const char* text) const {
  if (isRightToLeftUiLanguage()) return Label(text);
  return Label::withSuffix(tr(STR_ARROW_RIGHT), text);
}

const char* MappedInputManager::resolveLabel(const Label label) const {
  const char* text = label.text != nullptr ? label.text : "";
  if (label.placement == Label::Placement::None || label.arrow == nullptr) return text;

  auto& buffer = labelBuffers[0];
  if (label.placement == Label::Placement::Prefix) {
    std::snprintf(buffer.data(), buffer.size(), "%s%s", label.arrow, text);
  } else {
    std::snprintf(buffer.data(), buffer.size(), "%s%s", text, label.arrow);
  }
  return buffer.data();
}

MappedInputManager::Labels MappedInputManager::mapLabels(const Label back, const Label confirm, const Label previous,
                                                         const Label next) const {
  const ButtonIndex mappedBack = mappedFrontButtonFor(Button::Back);
  const ButtonIndex mappedConfirm = mappedFrontButtonFor(Button::Confirm);
  const ButtonIndex mappedLeft = mappedFrontButtonFor(Button::Left);
  const ButtonIndex mappedRight = mappedFrontButtonFor(Button::Right);

  // Compose arrow labels into instance-owned buffers so returned pointers
  // remain valid until the next label mapping on this input manager.
  auto resolveLabelToBuffer = [&](const Label label, const size_t bufferIndex) -> const char* {
    const char* text = label.text != nullptr ? label.text : "";
    if (label.placement == Label::Placement::None || label.arrow == nullptr) return text;

    auto& buffer = labelBuffers[bufferIndex];
    if (label.placement == Label::Placement::Prefix) {
      std::snprintf(buffer.data(), buffer.size(), "%s%s", label.arrow, text);
    } else {
      std::snprintf(buffer.data(), buffer.size(), "%s%s", text, label.arrow);
    }
    return buffer.data();
  };
  const char* resolvedBack = resolveLabelToBuffer(back, 0);
  const char* resolvedConfirm = resolveLabelToBuffer(confirm, 1);
  const char* resolvedPrevious = resolveLabelToBuffer(previous, 2);
  const char* resolvedNext = resolveLabelToBuffer(next, 3);

  // Build the label order based on the configured hardware mapping.
  auto labelForHardware = [&](ButtonIndex hw) -> const char* {
    if (hw == mappedBack) return resolvedBack;
    if (hw == mappedConfirm) return resolvedConfirm;
    if (hw == mappedLeft) return resolvedPrevious;
    if (hw == mappedRight) return resolvedNext;
    return "";
  };

  return {labelForHardware(HalGPIO::BTN_BACK), labelForHardware(HalGPIO::BTN_CONFIRM),
          labelForHardware(HalGPIO::BTN_LEFT), labelForHardware(HalGPIO::BTN_RIGHT)};
}

int MappedInputManager::getPressedFrontButton() const {
  // Scan the raw front buttons in hardware order.
  // This bypasses remapping so the remap activity can capture physical presses.
  if (gpio.wasPressed(HalGPIO::BTN_BACK)) {
    return HalGPIO::BTN_BACK;
  }
  if (gpio.wasPressed(HalGPIO::BTN_CONFIRM)) {
    return HalGPIO::BTN_CONFIRM;
  }
  if (gpio.wasPressed(HalGPIO::BTN_LEFT)) {
    return HalGPIO::BTN_LEFT;
  }
  if (gpio.wasPressed(HalGPIO::BTN_RIGHT)) {
    return HalGPIO::BTN_RIGHT;
  }
  return -1;
}

int MappedInputManager::getReleasedFrontButton() const {
  // Scan the raw front buttons in hardware order.
  // This bypasses remapping for screens whose labels are fixed to physical slots.
  if (gpio.wasReleased(HalGPIO::BTN_BACK)) {
    return HalGPIO::BTN_BACK;
  }
  if (gpio.wasReleased(HalGPIO::BTN_CONFIRM)) {
    return HalGPIO::BTN_CONFIRM;
  }
  if (gpio.wasReleased(HalGPIO::BTN_LEFT)) {
    return HalGPIO::BTN_LEFT;
  }
  if (gpio.wasReleased(HalGPIO::BTN_RIGHT)) {
    return HalGPIO::BTN_RIGHT;
  }
  return -1;
}

bool MappedInputManager::isFrontButtonPressed(const uint8_t buttonIndex) const { return gpio.isPressed(buttonIndex); }

#ifdef SIMULATOR
void MappedInputManager::simulatorInjectPress(Button button) {
  const size_t idx = buttonIndex(button);
  simulatorPressed[idx] = true;
  simulatorReleased[idx] = false;
  simulatorHeld[idx] = true;
  simulatorPressStart[idx] = millis();
}

void MappedInputManager::simulatorInjectRelease(Button button) {
  const size_t idx = buttonIndex(button);
  simulatorReleasedHeldTime[idx] =
      simulatorHeld[idx] && simulatorPressStart[idx] > 0 ? millis() - simulatorPressStart[idx] : 0;
  simulatorPressed[idx] = false;
  simulatorReleased[idx] = true;
  simulatorHeld[idx] = false;
}

void MappedInputManager::simulatorClearInputFrame() {
  for (size_t i = 0; i < simulatorPressed.size(); ++i) {
    if (!simulatorHeld[i]) suppressedSimulatedFrontReleases &= ~(1u << i);
  }
  simulatorPressed.fill(false);
  simulatorReleased.fill(false);
}

#endif
