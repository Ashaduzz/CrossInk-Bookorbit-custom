#pragma once

#include <CrossPointSettings.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalTiltSensor.h>
#include <Logging.h>

#include <algorithm>
#include <cctype>
#include <string_view>

#include "GlobalActions.h"
#include "MappedInputManager.h"
#include "ReaderGrayscale.h"
#include "ReaderTiltPageTurn.h"
#include "components/UITheme.h"

namespace ReaderUtils {

constexpr unsigned long SKIP_HOLD_MS = 600;
constexpr unsigned long GO_HOME_MS = 1000;
// Hold duration to delete a row in the bookmark and clipping lists. Shared so the
// same gesture cannot drift apart between the two lists.
constexpr unsigned long DELETE_HOLD_MS = 1000;
constexpr uint8_t STATUS_BAR_TEXT_PADDING = 3;
// Gap between the top reader bar and the first line of book text. Kept at a few pixels
// (upstream: 0) so the first text line never touches the bar's clock.
constexpr int8_t TOP_STATUS_BAR_TEXT_PADDING = 4;

inline bool isNavigationLongPressAction(const uint8_t action) {
  return action == CrossPointSettings::LONG_MENU_HOME_READER || action == CrossPointSettings::LONG_MENU_BACK_HOME;
}

inline bool dispatchNavigationLongPressAction(const uint8_t action) {
  if (!isNavigationLongPressAction(action)) return false;
  return dispatchShortcutAction(action == CrossPointSettings::LONG_MENU_HOME_READER ? CrossPointSettings::HOME_READER
                                                                                    : CrossPointSettings::BACK_HOME);
}

inline bool isRtlBookLanguage(std::string_view tag) {
  if (tag.size() < 2 || (tag.size() > 2 && tag[2] != '-' && tag[2] != '_')) return false;
  const auto first = std::tolower(static_cast<unsigned char>(tag[0]));
  const auto second = std::tolower(static_cast<unsigned char>(tag[1]));
  return (first == 'h' && second == 'e') || (first == 'i' && second == 'w') || (first == 'a' && second == 'r') ||
         (first == 'f' && second == 'a');
}

inline GfxRenderer::Orientation toRendererOrientation(const uint8_t orientation) {
  switch (orientation) {
    case CrossPointSettings::ORIENTATION::PORTRAIT:
      return GfxRenderer::Orientation::Portrait;
    case CrossPointSettings::ORIENTATION::LANDSCAPE_CW:
      return GfxRenderer::Orientation::LandscapeClockwise;
    case CrossPointSettings::ORIENTATION::INVERTED:
      return GfxRenderer::Orientation::PortraitInverted;
    case CrossPointSettings::ORIENTATION::LANDSCAPE_CCW:
      return GfxRenderer::Orientation::LandscapeCounterClockwise;
    default:
      return GfxRenderer::Orientation::Portrait;
  }
}

inline void applyOrientation(GfxRenderer& renderer, const uint8_t orientation) {
  renderer.setOrientation(toRendererOrientation(orientation));
}

// Vertical position for the readers' full-screen fallback messages (empty chapter,
// page load error, out of bounds). Derived from the live screen height so the text
// stays centered in every orientation instead of sitting at a fixed portrait offset.
inline int messageCenterY(const GfxRenderer& renderer) { return renderer.getScreenHeight() / 2; }

inline int getTopStatusBarReservedHeight(const GfxRenderer& renderer) {
  const int statusBarHeight = UITheme::getReaderStatusBarHeight(ReaderStatusBarPosition::Top, renderer);
  if (statusBarHeight <= 0) {
    return 0;
  }

  int top, right, bottom, left;
  renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
  // Reader layout already includes the bezel margin; reserve only the remainder.
  return std::max(0, UITheme::getTopStatusBarY(renderer) + statusBarHeight - top);
}

inline bool bottomStatusBarHasTextLane() {
  const auto bar = SETTINGS.readerStatusBar(ReaderStatusBarPosition::Bottom);
  return !bar.hidden && bar.hasTextItems(halClock.canDisplayTime());
}

inline int getReaderFooterReservedHeight(const GfxRenderer& renderer, const bool automaticPageTurnActive) {
  if (SETTINGS.readerStatusBar(ReaderStatusBarPosition::Bottom).hidden) return SETTINGS.screenMarginVertical;
  const int statusBarHeight = UITheme::getInstance().getStatusBarHeight(renderer);
  if (automaticPageTurnActive && !bottomStatusBarHasTextLane()) {
    const int autoTurnBarHeight =
        readerStatusBarTotalHeight(ReaderStatusBarPosition::Bottom, true, UITheme::getProgressBarHeight(),
                                   UITheme::getReaderStatusBarTextHeight(renderer));
    return std::max(static_cast<int>(SETTINGS.screenMarginVertical),
                    std::max(statusBarHeight, autoTurnBarHeight) + STATUS_BAR_TEXT_PADDING);
  }
  return std::max(static_cast<int>(SETTINGS.screenMarginVertical),
                  static_cast<int>(statusBarHeight + STATUS_BAR_TEXT_PADDING));
}

inline uint8_t rotatedOrientation(const uint8_t orientation, const bool clockwise) {
  return clockwise ? (orientation + 1) % CrossPointSettings::ORIENTATION_COUNT
                   : (orientation + CrossPointSettings::ORIENTATION_COUNT - 1) % CrossPointSettings::ORIENTATION_COUNT;
}

inline uint8_t flippedOrientation(const uint8_t orientation) {
  return (orientation + 2) % CrossPointSettings::ORIENTATION_COUNT;
}

struct PageTurnResult {
  bool prev;
  bool next;
  bool fromSideBtn;
  bool fromTilt;
};

inline PageTurnResult detectPageTurn(const MappedInputManager& input) {
  const auto tilt = detectReaderTiltPageTurn(halTiltSensor, SETTINGS.tiltPageTurn, SETTINGS.tiltNextPageOnly);

  const bool frontPrev = input.wasReleased(MappedInputManager::Button::Left);
  const bool powerReleased = input.wasReleased(MappedInputManager::Button::Power);
  const bool shortPowerTurn = SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::PAGE_TURN && powerReleased &&
                              input.getHeldTime() < SETTINGS.getPowerButtonLongPressDuration();
  const bool longPowerTurn = SETTINGS.longPwrBtn == CrossPointSettings::SHORT_PWRBTN::PAGE_TURN && powerReleased &&
                             input.getHeldTime() >= SETTINGS.getPowerButtonLongPressDuration();
  const bool powerTurn = shortPowerTurn || longPowerTurn;
  const bool frontNext = input.wasReleased(MappedInputManager::Button::Right) || powerTurn;

  // Side-button actions are resolved by ReaderButtonShortcuts in each reader.
  return {tilt.prev || frontPrev, tilt.next || frontNext, false, tilt.prev || tilt.next};
}

enum class PageRefresh { Blocking, Async, GrayscaleBase };

// One helper, blocking or deferred: the async form starts the refresh and
// returns so the caller can overlap CPU work with the panel's refresh time.
// Async callers must not touch the framebuffer until
// renderer.waitRefreshComplete() and must rebuild the differential baseline
// before the next page turn (the tiled grayscale cleanup does).
inline void displayWithRefreshCycle(const GfxRenderer& renderer, int& pagesUntilFullRefresh,
                                    PageRefresh request = PageRefresh::Blocking) {
  // A negative countdown is reserved for the explicit Refresh Screen shortcut.
  // Regular cadence cleanup remains a HALF refresh at 1. The X4 retains its
  // prior clean HALF waveform; other panels use their full waveform.
  const auto mode = pagesUntilFullRefresh < 0    ? manualScreenRefreshMode()
                    : pagesUntilFullRefresh <= 1 ? HalDisplay::HALF_REFRESH
                                                 : HalDisplay::FAST_REFRESH;
  if (request == PageRefresh::Async) {
    renderer.displayBufferAsync(mode);
  } else if (request == PageRefresh::GrayscaleBase) {
    renderer.displayGrayscaleBase(mode);
  } else {
    renderer.displayBuffer(mode);
  }
  if (pagesUntilFullRefresh <= 1) {
    pagesUntilFullRefresh = SETTINGS.getRefreshFrequency();
  } else {
    pagesUntilFullRefresh--;
  }
}

// Show the framebuffer's page with planes that are already drawn. The base passes are
// the ones a page drawn on the spot uses, cleanup turns included.
inline void displayPreparedGrayscale(const GfxRenderer& renderer, int& pagesUntilFullRefresh, const uint8_t* lsb,
                                     const uint8_t* msb) {
  if (renderer.combinesGrayscaleBase()) {
    displayWithRefreshCycle(renderer, pagesUntilFullRefresh, PageRefresh::GrayscaleBase);
  } else if (pagesUntilFullRefresh <= 1) {
    renderer.displayBuffer(pagesUntilFullRefresh < 0 ? manualScreenRefreshMode() : HalDisplay::HALF_REFRESH);
    renderer.preconditionGrayscale();
    pagesUntilFullRefresh = SETTINGS.getRefreshFrequency();
  } else {
    renderer.displayGrayscaleBase(HalDisplay::FAST_REFRESH);
    pagesUntilFullRefresh--;
  }
  renderer.copyGrayscalePlanes(lsb, msb);
  renderer.displayGrayBuffer();
  renderer.cleanupGrayscaleWithFrameBuffer();
}

}  // namespace ReaderUtils
