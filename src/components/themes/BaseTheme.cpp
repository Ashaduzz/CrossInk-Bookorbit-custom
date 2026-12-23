#include "BaseTheme.h"

#if FREEINK_DEVICE_PICCO && CROSSINK_BATTERY_DIAG_LOG
#include "util/BatteryDiagnosticLog.h"
#endif

#include <Bitmap.h>
#include <FreeInkUIGfxRenderer.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalScreenCalibration.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "AppCapabilities.h"
#include "CrossPointSettings.h"
#include "DeviceCapabilities.h"
#include "I18n.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "components/HeaderDate.h"
#include "components/TouchActionButtons.h"
#include "components/TouchRegistry.h"
#include "components/UIScale.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "fontIds.h"
#include "network/HomeWifi.h"

void BaseTheme::drawBatteryOutline(const GfxRenderer& renderer, int x, int y, int battWidth, int rectHeight,
                                   const bool foregroundBlack) {
  // Top line
  renderer.drawLine(x + 1, y, x + battWidth - 3, y, foregroundBlack);
  // Bottom line
  renderer.drawLine(x + 1, y + rectHeight - 1, x + battWidth - 3, y + rectHeight - 1, foregroundBlack);
  // Left line
  renderer.drawLine(x, y + 1, x, y + rectHeight - 2, foregroundBlack);
  // Battery end
  renderer.drawLine(x + battWidth - 2, y + 1, x + battWidth - 2, y + rectHeight - 2, foregroundBlack);
  renderer.drawPixel(x + battWidth - 1, y + 3, foregroundBlack);
  renderer.drawPixel(x + battWidth - 1, y + rectHeight - 4, foregroundBlack);
  renderer.drawLine(x + battWidth - 1, y + 4, x + battWidth - 1, y + rectHeight - 5, foregroundBlack);
}

void BaseTheme::drawBatteryLightningBolt(const GfxRenderer& renderer, int boltX, int boltY,
                                         const bool foregroundBlack) {
  // Draw lightning bolt (white/inverted on black fill for visibility)
  renderer.drawLine(boltX + 4, boltY + 0, boltX + 5, boltY + 0, foregroundBlack);
  renderer.drawLine(boltX + 3, boltY + 1, boltX + 4, boltY + 1, foregroundBlack);
  renderer.drawLine(boltX + 2, boltY + 2, boltX + 5, boltY + 2, foregroundBlack);
  renderer.drawLine(boltX + 3, boltY + 3, boltX + 4, boltY + 3, foregroundBlack);
  renderer.drawLine(boltX + 2, boltY + 4, boltX + 3, boltY + 4, foregroundBlack);
  renderer.drawLine(boltX + 1, boltY + 5, boltX + 4, boltY + 5, foregroundBlack);
  renderer.drawLine(boltX + 2, boltY + 6, boltX + 3, boltY + 6, foregroundBlack);
  renderer.drawLine(boltX + 1, boltY + 7, boltX + 2, boltY + 7, foregroundBlack);
}

void BaseTheme::fillBatteryIcon(const GfxRenderer& renderer, Rect rect, uint16_t percentage,
                                const bool foregroundBlack) const {
  const bool charging = gpio.isUsbConnected();

  if (charging) {
    // Solid fill when charging so lightning bolt is visible.
    renderer.fillRect(rect.x + 2, rect.y + 2, rect.width - 5, rect.height - 4, foregroundBlack);
    drawBatteryLightningBolt(renderer, rect.x + 4, rect.y + 2, !foregroundBlack);
  } else {
    if (percentage > 10) {
      renderer.fillRect(rect.x + 2, rect.y + 2, 3, rect.height - 4, foregroundBlack);
    }
    if (percentage > 40) {
      renderer.fillRect(rect.x + 6, rect.y + 2, 3, rect.height - 4, foregroundBlack);
    }
    if (percentage > 70) {
      renderer.fillRect(rect.x + 10, rect.y + 2, 3, rect.height - 4, foregroundBlack);
    }
  }
}

#if CROSSINK_APP_HOME_WIFI
namespace {
// Wi-Fi at Home's status-bar icon: two arcs over a dot, one row per entry, bit 14 leftmost.
constexpr int WIFI_ICON_WIDTH = 15;
constexpr int WIFI_ICON_HEIGHT = 11;
constexpr int WIFI_ICON_GAP = 6;
constexpr uint16_t WIFI_ICON_ROWS[WIFI_ICON_HEIGHT] = {0x07F0, 0x1FFC, 0x3006, 0x6003, 0x03E0, 0x0FF8,
                                                       0x180C, 0x0000, 0x01C0, 0x01C0, 0x01C0};

void drawWifiIcon(const GfxRenderer& renderer, const int x, const int y, const bool black) {
  for (int row = 0; row < WIFI_ICON_HEIGHT; ++row) {
    for (int col = 0; col < WIFI_ICON_WIDTH; ++col) {
      if (WIFI_ICON_ROWS[row] & (1U << (WIFI_ICON_WIDTH - 1 - col))) renderer.drawPixel(x + col, y + row, black);
    }
  }
}
}  // namespace
#endif

void BaseTheme::drawBatteryLeft(const GfxRenderer& renderer, Rect rect, const uint16_t percentage,
                                const bool showPercentage, const bool foregroundBlack, const int fontId) const {
  // Left aligned: icon on left, percentage on right (reader mode)
  // The icon's nub makes its visual center sit slightly below its bounding
  // box. Lift it one pixel to center it with the percentage text.
  const int y = rect.y + 5 + (renderer.getLineHeight(fontId) - renderer.getLineHeight(SMALL_FONT_ID)) / 2;

  if (showPercentage) {
    const auto percentageText = std::to_string(percentage) + "%";
    renderer.drawText(fontId, rect.x + batteryPercentSpacing + rect.width, rect.y, percentageText.c_str(),
                      foregroundBlack);
  }

  const Rect iconRect{rect.x, y, rect.width, rect.height};
  drawBatteryOutline(renderer, rect.x, y, rect.width, rect.height, foregroundBlack);
  fillBatteryIcon(renderer, iconRect, percentage, foregroundBlack);
}

void BaseTheme::drawBatteryRight(const GfxRenderer& renderer, Rect rect, const uint16_t percentage,
                                 const bool showPercentage, const bool foregroundBlack, const int fontId) const {
  // Right aligned: percentage on left, icon on right (UI headers)
  // rect.x is already positioned for the icon (drawHeader calculated it)
  const int y = rect.y + 5 + (renderer.getLineHeight(fontId) - renderer.getLineHeight(SMALL_FONT_ID)) / 2;

  if (showPercentage) {
    const auto percentageText = std::to_string(percentage) + "%";
    const int textWidth = renderer.getTextWidth(fontId, percentageText.c_str());
    renderer.drawText(fontId, rect.x - textWidth - batteryPercentSpacing, rect.y, percentageText.c_str(),
                      foregroundBlack);
  }

  const Rect iconRect{rect.x, y, rect.width, rect.height};
  drawBatteryOutline(renderer, rect.x, y, rect.width, rect.height, foregroundBlack);
  fillBatteryIcon(renderer, iconRect, percentage, foregroundBlack);
}

void BaseTheme::drawProgressBar(const GfxRenderer& renderer, Rect rect, const size_t current,
                                const size_t total) const {
  if (total == 0) {
    return;
  }

  // Use 64-bit arithmetic to avoid overflow for large files
  const int percent = static_cast<int>((static_cast<uint64_t>(current) * 100) / total);

  // Draw outline
  renderer.drawRect(rect.x, rect.y, rect.width, rect.height);

  // Draw filled portion
  const int fillWidth = (rect.width - 4) * percent / 100;
  if (fillWidth > 0) {
    renderer.fillRect(rect.x + 2, rect.y + 2, fillWidth, rect.height - 4);
  }

  // Draw percentage text centered below bar. snprintf into a stack buffer, not a
  // std::string: this runs on every progress repaint, including mid-download while
  // the TLS session needs its own tight heap headroom (see HttpDownloader heap notes).
  char percentText[8];
  snprintf(percentText, sizeof(percentText), "%d%%", percent);
  renderer.drawCenteredText(UI_10_FONT_ID, rect.y + rect.height + 15, percentText);
}

Rect BaseTheme::drawPopup(const GfxRenderer& renderer, const char* message, const bool preserveBackdrop) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int marginX = metrics.popupMarginX;
  const int marginY = metrics.popupMarginY;
  const int frameThickness = metrics.popupFrameThickness;
  const EpdFontFamily::Style popupFontFamily = metrics.popupTextBold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const auto visible = renderer.truncatedText(
      UI_12_FONT_ID, message, std::max(0, safe.width - 2 * (marginX + frameThickness)), popupFontFamily);
  const int textWidth = renderer.getTextWidth(UI_12_FONT_ID, visible.c_str(), popupFontFamily);
  const int textHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int w = textWidth + marginX * 2;
  const int h = textHeight + marginY * 2;
  const int x = safe.x + (safe.width - w) / 2;
  const int y = std::clamp(safe.y + static_cast<int>(safe.height * metrics.popupTopOffsetRatio),
                           safe.y + frameThickness, safe.y + safe.height - h - frameThickness);

  const int backupX = x - frameThickness;
  const int backupY = y - frameThickness;
  const int backupW = w + frameThickness * 2;
  const int backupH = h + frameThickness * 2;
  // Only the small popup rectangle is retained, briefly, rather than another
  // framebuffer. Allocation failure skips feedback without damaging the page.
  std::unique_ptr<uint8_t[]> backdrop;
  if (preserveBackdrop) {
    const size_t bytes = renderer.getRegionByteSize(backupX, backupY, backupW, backupH);
    if (bytes != 0) backdrop = makeUniqueNoThrow<uint8_t[]>(bytes);
    if (!backdrop || !renderer.copyRegionToBuffer(backupX, backupY, backupW, backupH, backdrop.get(), bytes)) {
      LOG_ERR("GUI", "Unable to preserve popup backdrop");
      return Rect{};
    }
  }

  const bool useRoundedPopup = metrics.popupCornerRadius > 0;
  if (useRoundedPopup) {
    renderer.fillRoundedRect(x - frameThickness, y - frameThickness, w + frameThickness * 2, h + frameThickness * 2,
                             metrics.popupCornerRadius + frameThickness, Color::White);
    renderer.fillRoundedRect(x, y, w, h, metrics.popupCornerRadius, Color::Black);
  } else {
    renderer.fillRect(x - frameThickness, y - frameThickness, w + frameThickness * 2, h + frameThickness * 2, true);
    renderer.fillRect(x, y, w, h, false);
  }

  const int textX = x + (w - textWidth) / 2;
  const int textY = y + marginY + metrics.popupTextBaselineOffsetY;
  renderer.drawText(UI_12_FONT_ID, textX, textY, visible.c_str(), metrics.popupTextInverted, popupFontFamily);
  renderer.displayBuffer();
  if (backdrop) {
    renderer.copyBufferToRegion(backupX, backupY, backupW, backupH, backdrop.get(),
                                renderer.getRegionByteSize(backupX, backupY, backupW, backupH));
  }
  return Rect{x, y, w, h};
}

void BaseTheme::fillPopupProgress(const GfxRenderer& renderer, const Rect& layout, const int progress) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int barHeight = metrics.popupProgressBarHeight;
  const int barWidth =
      std::max(0, layout.width - metrics.popupMarginX * 2);  // twice the margin in drawPopup to match text width
  const int barX = layout.x + (layout.width - barWidth) / 2;
  const int barY = layout.y + layout.height - metrics.popupMarginY / 2 - barHeight / 2 - 1;
  if (barWidth <= 0 || barHeight <= 0) {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  const int scaledProgress = metrics.popupProgressClampPercent ? std::clamp(progress, 0, 100) : progress;
  const int fillWidth = barWidth * scaledProgress / 100;

  if (metrics.popupProgressDrawOutline) {
    renderer.drawRect(barX, barY, barWidth, barHeight, 1, metrics.popupProgressOutlineInverted);
  }
  if (fillWidth > 0) {
    renderer.fillRect(barX, barY, fillWidth, barHeight, metrics.popupProgressFillInverted);
  }

  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void BaseTheme::drawReaderStatusBar(const GfxRenderer& renderer, const ReaderStatusBarPosition position,
                                    const ReaderStatusBarContent& content,
                                    const ReaderStatusBarConfig* overrideConfig) const {
  const ReaderStatusBarConfig config = overrideConfig ? *overrideConfig : SETTINGS.readerStatusBar(position);
  if (config.hidden) return;
  const ThemeMetrics& metrics = UITheme::getInstance().getMetrics();
  const int fontId = content.outsideReader ? UITheme::getDisplayStatusBarFontId() : UITheme::getReaderStatusBarFontId();
  const int textLaneHeight = content.outsideReader ? UITheme::getDisplayStatusBarTextHeight(renderer)
                                                   : UITheme::getReaderStatusBarTextHeight(renderer);
  const bool top = position == ReaderStatusBarPosition::Top;
  const bool foregroundBlack = !content.darkMode;
  // Not isAvailable(): this fork also shows the clock on boards without a clock chip.
  const bool clockAvailable = halClock.canDisplayTime() || content.previewClock != nullptr;
  const bool hasText = config.hasTextItems(clockAvailable) || (!top && content.autoTurnLabel != nullptr);
  const int progressHeight = config.progressBar != CrossPointSettings::HIDE_PROGRESS
                                 ? static_cast<int>((config.progressBarThickness + 1) * 2)
                                 : 0;
  const int progressSpace = progressHeight > 0 ? progressHeight + metrics.progressBarMarginTop : 0;
  const int textHeight = hasText ? textLaneHeight : 0;
  const int totalHeight = readerStatusBarTotalHeight(position, hasText, progressSpace, textLaneHeight);
  if (totalHeight <= 0) return;

  int marginTop, marginRight, marginBottom, marginLeft;
  renderer.getOrientedViewableTRBL(&marginTop, &marginRight, &marginBottom, &marginLeft);
  const auto corners = renderer.getViewableInsets().corners(static_cast<unsigned>(renderer.getOrientation()));
  marginLeft = std::max(marginLeft, corners[top ? 0 : 3]);
  marginRight = std::max(marginRight, corners[top ? 1 : 2]);
  const int screenWidth = renderer.getScreenWidth();
  const int edgeY = content.previewOriginY >= 0
                        ? content.previewOriginY
                        : (top ? UITheme::getTopStatusBarY(renderer) + content.edgePadding
                               : renderer.getScreenHeight() - marginBottom - totalHeight - content.edgePadding);
  const int textY =
      edgeY + (top ? progressSpace : 0) +
      (hasText ? (top ? ReaderStatusBarConfig::TOP_TEXT_INSET : (textHeight - renderer.getLineHeight(fontId)) / 2) : 0);

  const float chapterProgress =
      content.chapterProgress >= 0
          ? content.chapterProgress
          : (content.chapterPageCount > 0 ? 100.0f * content.chapterPage / content.chapterPageCount : 0.0f);
  if (progressHeight > 0 && content.showProgress) {
    const float percent =
        config.progressBar == CrossPointSettings::BOOK_PROGRESS ? content.bookProgress : chapterProgress;
    const int bookmarkOffset = !top && !hasText && content.bookmarked
                                   ? metrics.statusBarHorizontalMargin + 1 + ReaderStatusBarConfig::BOOKMARK_WIDTH + 4
                                   : 0;
    const int dogEarOffset = top ? content.topRightReserve : 0;
    const int barWidth = std::max(0, screenWidth - marginLeft - marginRight - bookmarkOffset - dogEarOffset);
    const int filled = static_cast<int>(barWidth * std::clamp(percent, 0.0f, 100.0f) / 100.0f);
    const int barY = top ? edgeY : edgeY + totalHeight - progressHeight;
    renderer.fillRect(marginLeft + bookmarkOffset, barY, filled, progressHeight, foregroundBlack);
  }
  int bookmarkReserve = 0;
  if (!top && content.bookmarked) {
    constexpr int bookmarkWidth = ReaderStatusBarConfig::BOOKMARK_WIDTH;
    constexpr int bookmarkHeight = ReaderStatusBarConfig::BOOKMARK_HEIGHT;
    const int bookmarkY = hasText ? textY + (metrics.batteryHeight - bookmarkHeight) / 2 + 5 +
                                        (renderer.getLineHeight(fontId) - renderer.getLineHeight(SMALL_FONT_ID)) / 2
                                  : edgeY;
    const int bookmarkX = marginLeft + metrics.statusBarHorizontalMargin + 1;
    renderer.fillRect(bookmarkX, bookmarkY, bookmarkWidth, bookmarkHeight, foregroundBlack);
    const int notchX[3] = {bookmarkX, bookmarkX + bookmarkWidth, bookmarkX + bookmarkWidth / 2};
    const int notchY[3] = {bookmarkY + bookmarkHeight, bookmarkY + bookmarkHeight, bookmarkY + bookmarkHeight - 5};
    renderer.fillPolygon(notchX, notchY, 3, content.darkMode);
    bookmarkReserve = bookmarkWidth + 4;
  }
  if (!hasText) return;

  const bool batteryIcon = config.batteryStyle != ReaderStatusBarBatteryStyle::PercentOnly;
  const bool batteryPercent = config.batteryStyle != ReaderStatusBarBatteryStyle::IconOnly;
  // Measure and draw the same value even when the battery poll interval expires mid-render.
  const uint16_t batteryPercentage =
      content.batteryPercentage >= 0
          ? static_cast<uint16_t>(content.batteryPercentage)
          : (config.contains(ReaderStatusBarItem::Battery) ? powerManager.getBatteryPercentage() : 0);
  const auto itemText = [&](const ReaderStatusBarItem item, char* scratch, const size_t len) -> const char* {
    switch (item) {
      case ReaderStatusBarItem::Date:
        return formatHeaderDateText(scratch, len) ? scratch : nullptr;
      case ReaderStatusBarItem::Clock:
        if (content.previewClock) return content.previewClock;
        return halClock.formatCurrentTime(scratch, len, SETTINGS.clockUtcOffsetQ, SETTINGS.clockFormat == 1) ? scratch
                                                                                                             : nullptr;
      case ReaderStatusBarItem::Battery:
        // Icon styles are drawn separately; percentage-only renders as plain text.
        snprintf(scratch, len, "%u%%", static_cast<unsigned>(batteryPercentage));
        return scratch;
      case ReaderStatusBarItem::TimeLeftBook:
        return content.timeLeftBook;
      case ReaderStatusBarItem::TimeLeftChapter:
        return content.timeLeftChapter;
      case ReaderStatusBarItem::ChapterPageCount:
        if (!content.showProgress || content.chapterPageCount <= 0) return nullptr;
        snprintf(scratch, len, "%s%d/%d", content.pageCountEstimated ? "~" : "", content.chapterPage,
                 content.chapterPageCount);
        return scratch;
      case ReaderStatusBarItem::StablePageNumber:
        if (!content.showProgress || content.stablePageCount <= 0 || content.stablePage <= 0) return nullptr;
        snprintf(scratch, len, "%d/%d", content.stablePage, content.stablePageCount);
        return scratch;
      case ReaderStatusBarItem::BookProgressPercentage:
        if (!content.showProgress) return nullptr;
        snprintf(scratch, len, "%.*f%%", static_cast<int>(config.percentageFormat), content.bookProgress);
        return scratch;
      case ReaderStatusBarItem::ChapterProgressPercentage:
        if (!content.showProgress || (content.chapterProgress < 0 && content.chapterPageCount <= 0)) return nullptr;
        snprintf(scratch, len, "%.*f%%", static_cast<int>(config.percentageFormat), chapterProgress);
        return scratch;
      case ReaderStatusBarItem::TitleBook:
        return content.bookTitle;
      case ReaderStatusBarItem::TitleChapter:
        return content.chapterTitle;
      default:
        return nullptr;
    }
  };
  const auto measurePlainItem = [&](const ReaderStatusBarItem item, const int maxWidth) {
    if (item == ReaderStatusBarItem::Battery && batteryIcon) {
      int width = metrics.batteryWidth;
      if (batteryPercent) {
        char percent[8];
        snprintf(percent, sizeof(percent), "%u%%", static_cast<unsigned>(batteryPercentage));
        width += batteryPercentSpacing + renderer.getTextWidth(fontId, percent);
      }
      return width;
    }
    char scratch[48];
    const char* value = itemText(item, scratch, sizeof(scratch));
    return value && value[0] ? std::min(maxWidth, renderer.getTextWidth(fontId, value)) : 0;
  };
  const auto drawPlainItem = [&](const ReaderStatusBarItem item, const int x, const int allowedWidth,
                                 const bool alignRight) {
    if (item == ReaderStatusBarItem::Battery && batteryIcon) {
      if (allowedWidth < metrics.batteryWidth) return;
      char percent[8];
      snprintf(percent, sizeof(percent), "%u%%", static_cast<unsigned>(batteryPercentage));
      const bool showPercent = batteryPercent && allowedWidth >= metrics.batteryWidth + batteryPercentSpacing +
                                                                     renderer.getTextWidth(fontId, percent);
#if FREEINK_DEVICE_PICCO && CROSSINK_BATTERY_DIAG_LOG
      if (showPercent && !content.previewClock)
        BatteryDiagnosticLog::noteDisplayPercent(batteryPercentage, textY + renderer.getLineHeight(fontId));
#endif
      if (top && alignRight) {
        drawBatteryRight(
            renderer, Rect{x + allowedWidth - metrics.batteryWidth, textY, metrics.batteryWidth, metrics.batteryHeight},
            batteryPercentage, showPercent, foregroundBlack, fontId);
      } else {
        drawBatteryLeft(renderer, Rect{x, textY, metrics.batteryWidth, metrics.batteryHeight}, batteryPercentage,
                        showPercent, foregroundBlack, fontId);
      }
      return;
    }
    char scratch[48];
    const char* value = itemText(item, scratch, sizeof(scratch));
    if (!value || !value[0] || allowedWidth <= 0) return;
    std::string clipped;
    int width = renderer.getTextWidth(fontId, value);
    if (width > allowedWidth) {
      clipped = renderer.truncatedText(fontId, value, allowedWidth);
      value = clipped.c_str();
      width = renderer.getTextWidth(fontId, value);
    }
    renderer.drawText(fontId, x + (alignRight ? allowedWidth - width : 0), textY, value, foregroundBlack);
#if FREEINK_DEVICE_PICCO && CROSSINK_BATTERY_DIAG_LOG
    if (item == ReaderStatusBarItem::Battery && clipped.empty() && !content.previewClock)
      BatteryDiagnosticLog::noteDisplayPercent(batteryPercentage, textY + renderer.getLineHeight(fontId));
#endif
  };

#if CROSSINK_APP_HOME_WIFI
  // Wi-Fi at Home's icon rides just left of the battery on the screens outside a book.
  const bool wifiIcon = content.outsideReader && HomeWifi::isConnected();
  constexpr int wifiSlotWidth = WIFI_ICON_WIDTH + WIFI_ICON_GAP;
  const auto measureItem = [&](const ReaderStatusBarItem item, const int maxWidth) {
    const int width = measurePlainItem(item, maxWidth);
    return item == ReaderStatusBarItem::Battery && wifiIcon && width > 0 ? width + wifiSlotWidth : width;
  };
  const auto drawItem = [&](const ReaderStatusBarItem item, const int x, const int allowedWidth,
                            const bool alignRight) {
    const int batteryWidth =
        item == ReaderStatusBarItem::Battery && wifiIcon ? measurePlainItem(item, allowedWidth) : 0;
    if (batteryWidth <= 0 || allowedWidth < batteryWidth + wifiSlotWidth) {
      drawPlainItem(item, x, allowedWidth, alignRight);
      return;
    }
    const int groupX = alignRight ? x + allowedWidth - batteryWidth - wifiSlotWidth : x;
    // Level with the battery outline (drawBatteryLeft/Right).
    const int iconY = textY + 5 + (renderer.getLineHeight(fontId) - renderer.getLineHeight(SMALL_FONT_ID)) / 2 +
                      (metrics.batteryHeight - WIFI_ICON_HEIGHT) / 2;
    drawWifiIcon(renderer, groupX, iconY, foregroundBlack);
    drawPlainItem(item, groupX + wifiSlotWidth, batteryWidth, alignRight);
  };
#else
  const auto& measureItem = measurePlainItem;
  const auto& drawItem = drawPlainItem;
#endif

  constexpr int itemGap = 8;
  int leftEdge =
      top ? std::max(marginLeft, StatusBarMetrics::sideInset) : marginLeft + metrics.statusBarHorizontalMargin + 1;
  int rightEdge = screenWidth - (top ? std::max(marginRight, StatusBarMetrics::sideInset)
                                     : marginRight + metrics.statusBarHorizontalMargin);
  // A dog-eared page: the right-hand items (the battery, most often) move left of the fold.
  if (top && content.topRightReserve > 0)
    rightEdge = std::min(rightEdge, screenWidth - marginRight - content.topRightReserve);
  if (content.horizontalBounds) {
    // A header can be narrower than the screen because of button-hint gutters.
    leftEdge = std::max(leftEdge, content.horizontalBounds->x + StatusBarMetrics::sideInset);
    rightEdge = std::min(rightEdge,
                         content.horizontalBounds->x + content.horizontalBounds->width - StatusBarMetrics::sideInset);
  }
  const int available = std::max(0, rightEdge - leftEdge);

  if (config.centered) {
    // One centered group in slot order; the bottom bar's auto-turn label still replaces the center item.
    std::array<ReaderStatusBarItem, ReaderStatusBarConfig::SLOT_COUNT> items = config.slots;
    if (!top && content.autoTurnLabel) items[ReaderStatusBarConfig::CENTER] = ReaderStatusBarItem::TitleChapter;
    std::array<int, ReaderStatusBarConfig::SLOT_COUNT> itemWidths{};
    for (unsigned i = 0; i < itemWidths.size(); ++i) itemWidths[i] = measureItem(items[i], available);
    const char* glyph = readerStatusBarSeparatorGlyph(config.separator);
    const int groupCenterX =
        content.horizontalBounds ? content.horizontalBounds->x + content.horizontalBounds->width / 2 : screenWidth / 2;
    const int separatorWidth = renderer.getTextWidth(fontId, glyph);
    auto group = layoutCenteredReaderStatusBarItems(leftEdge, rightEdge, groupCenterX, itemWidths, separatorWidth,
                                                    bookmarkReserve);
    // Ellipsized text ends short of its trimmed slot; lay out again on the drawn widths so no gap is left.
    bool trimmed = false;
    for (unsigned i = 0; i < items.size(); ++i) {
      if (group.widths[i] <= 0 || group.widths[i] >= itemWidths[i]) continue;
      if (items[i] == ReaderStatusBarItem::Battery && batteryIcon) {
        // A squeezed battery drops its percentage, or disappears, so no separator sits beside a gap.
        itemWidths[i] = group.widths[i] >= metrics.batteryWidth ? metrics.batteryWidth : 0;
        trimmed = true;
        continue;
      }
      char scratch[48];
      const char* value = itemText(items[i], scratch, sizeof(scratch));
      if (!value || !value[0]) continue;
      // +1 because truncatedText keeps only candidates strictly narrower than the limit, so drawItem
      // reproduces this same string instead of dropping another character.
      itemWidths[i] = renderer.getTextWidth(fontId, renderer.truncatedText(fontId, value, group.widths[i]).c_str()) + 1;
      trimmed = true;
    }
    if (trimmed) {
      group = layoutCenteredReaderStatusBarItems(leftEdge, rightEdge, groupCenterX, itemWidths, separatorWidth,
                                                 bookmarkReserve);
    }
    for (unsigned i = 0; i < items.size(); ++i) {
      if (group.widths[i] > 0) drawItem(items[i], group.x[i], group.widths[i], false);
    }
    for (int i = 0; i < group.separatorCount; ++i) {
      renderer.drawText(fontId, group.separatorX[i], textY, glyph, foregroundBlack);
    }
    return;
  }

  std::array<int, ReaderStatusBarConfig::SLOT_COUNT> widths{};
  for (unsigned i = ReaderStatusBarConfig::LEFT_FIRST; i <= ReaderStatusBarConfig::LEFT_THIRD; ++i) {
    widths[i] = measureItem(config.slots[i], available);
  }
  for (unsigned i = ReaderStatusBarConfig::RIGHT_FIRST; i <= ReaderStatusBarConfig::RIGHT_THIRD; ++i) {
    widths[i] = measureItem(config.slots[i], available);
  }
  fitReaderStatusBarSideWidths(widths, available, bookmarkReserve, itemGap);
  const auto placement = layoutReaderStatusBarItems(leftEdge, rightEdge, widths, bookmarkReserve, itemGap);
  for (unsigned i = ReaderStatusBarConfig::LEFT_FIRST; i <= ReaderStatusBarConfig::LEFT_THIRD; ++i) {
    if (widths[i] > 0) drawItem(config.slots[i], placement.x[i], widths[i], false);
  }
  for (unsigned i = ReaderStatusBarConfig::RIGHT_FIRST; i <= ReaderStatusBarConfig::RIGHT_THIRD; ++i) {
    if (widths[i] > 0) drawItem(config.slots[i], placement.x[i], widths[i], true);
  }

  const int centerWidth = placement.centerRight - placement.centerLeft;
  const auto centerItem =
      !top && content.autoTurnLabel ? ReaderStatusBarItem::TitleChapter : config.slots[ReaderStatusBarConfig::CENTER];
  if (centerWidth > 0) {
    const int width = measureItem(centerItem, centerWidth);
    if (width > 0) {
      const int centerX = content.horizontalBounds
                              ? content.horizontalBounds->x + (content.horizontalBounds->width - width) / 2
                              : (screenWidth - width) / 2;
      const int centeredX = std::clamp(centerX, placement.centerLeft, placement.centerRight - width);
      drawItem(centerItem, centeredX, width, false);
    }
  }
}

#ifdef SIMULATOR
static int g_lastDisplayStatusBarOriginY = -1;
int BaseTheme::takeLastDisplayStatusBarOriginY() {
  const int origin = g_lastDisplayStatusBarOriginY;
  g_lastDisplayStatusBarOriginY = -1;
  return origin;
}
#endif

void BaseTheme::drawDisplayStatusBar(const GfxRenderer& renderer, const int topY, const Rect* horizontalBounds) const {
  ReaderStatusBarContent content;
  content.outsideReader = true;
  content.horizontalBounds = horizontalBounds;
  // Every screen shares the reader's calibrated row. Only deliberate downward displacement (for example a
  // top button-hint gutter) moves the bar below it; legacy topPadding rects and getHeaderRect() rects must
  // not pull it off the row.
  const int rowTop = UITheme::getHeaderRect(renderer, 0).y;
  const int row = UITheme::getTopStatusBarY(renderer);
  const bool displaced = topY > std::max(rowTop, static_cast<int>(UITheme::getInstance().getMetrics().topPadding));
  content.previewOriginY = displaced ? topY + (row - rowTop) : row;
#ifdef SIMULATOR
  g_lastDisplayStatusBarOriginY = content.previewOriginY;
#endif
  const auto config = SETTINGS.displayStatusBar.asReaderConfig();
  drawReaderStatusBar(renderer, ReaderStatusBarPosition::Top, content, &config);
}

void BaseTheme::drawHelpText(const GfxRenderer& renderer, Rect rect, const char* label) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  auto truncatedLabel =
      renderer.truncatedText(SMALL_FONT_ID, label, rect.width - metrics.contentSidePadding * 2, EpdFontFamily::REGULAR);
  const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, truncatedLabel.c_str());
  renderer.drawText(SMALL_FONT_ID, rect.x + (rect.width - textWidth) / 2, rect.y, truncatedLabel.c_str());
}

void BaseTheme::drawTextField(const GfxRenderer& renderer, Rect rect, const int textWidth, bool cursorMode,
                              int contentStartX, int contentWidth) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int lineY = rect.y + rect.height + lineHeight + metrics.verticalSpacing;
  const int thickness = cursorMode ? metrics.textFieldCursorThickness : metrics.textFieldNormalThickness;
  if (contentWidth > 0) {
    renderer.drawLine(rect.x + contentStartX, lineY,
                      rect.x + contentStartX + contentWidth + metrics.textFieldLineEndOffset, lineY, thickness, true);
  } else {
    const int lineW = textWidth + metrics.textFieldHorizontalPadding * 2;
    const int lineStart = rect.x + (rect.width - lineW) / 2;
    renderer.drawLine(lineStart, lineY, lineStart + lineW + metrics.textFieldLineEndOffset, lineY, thickness, true);
  }
}

void BaseTheme::drawOptionPopup(const GfxRenderer& renderer, const char* title, OptionLabels options, int selectedIndex,
                                const bool showConfirmationFooter, const char* cancelLabel, const char* saveLabel,
                                const bool saveFocused, const int primaryOptionIndex, const char* noteLabel,
                                const char* noteBody, const int firstOptionIndex, const char* secondNoteLabel,
                                const char* secondNoteBody) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int pageWidth = safe.width;
  const int pageHeight = safe.height;

  const int optionFontId = uiScaleSpec().bodyFontId;
  const EpdFontFamily::Style optionStyle =
      metrics.optionPopupOptionFontBold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;

#if CROSSINK_APP_CAP_TOUCH
  const bool touchActionStyle = gpio.hasTouch() && primaryOptionIndex >= 0 && options.size() == 2;
  const int itemSpacing = touchActionStyle ? TouchActionButtons::kDefaultGap : metrics.optionPopupItemSpacing;
#else
  const int itemSpacing = metrics.optionPopupItemSpacing;
#endif
  const int innerPadding = metrics.optionPopupInnerPadding;
  const int selectionHPadding = metrics.optionPopupSelectionHPadding;
  const int selectionVPadding = metrics.optionPopupSelectionVPadding;

  const int optionLineHeight = renderer.getLineHeight(optionFontId);
  const int titleLineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const bool hasNote = noteLabel && noteBody;
  const int noteLineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int noteHeight = hasNote ? noteLineHeight * 2 + metrics.optionPopupTitleGap : 0;
#if CROSSINK_APP_CAP_TOUCH
  const int rowHeight =
      touchActionStyle ? TouchActionButtons::kDefaultHeight : optionLineHeight + selectionVPadding * 2;
#else
  const int rowHeight = optionLineHeight + selectionVPadding * 2;
#endif

  int maxTextWidth = renderer.getTextWidth(UI_12_FONT_ID, title, EpdFontFamily::BOLD);
  for (size_t i = 0; i < options.size(); ++i) {
    const char* opt = options[i];
    const auto style = primaryOptionIndex == static_cast<int>(i) ? EpdFontFamily::BOLD : optionStyle;
    int w = renderer.getTextWidth(optionFontId, opt, style);
    if (w > maxTextWidth) maxTextWidth = w;
  }
  if (hasNote) {
    const int noteLabelWidth = renderer.getTextWidth(UI_10_FONT_ID, noteLabel, EpdFontFamily::BOLD);
    const int noteBodyWidth = renderer.getTextWidth(UI_10_FONT_ID, noteBody);
    const int noteWidth = noteLabelWidth + renderer.getSpaceWidth(UI_10_FONT_ID) + noteBodyWidth;
    maxTextWidth = std::max(maxTextWidth, noteWidth);
    if (secondNoteLabel && secondNoteBody) {
      const int secondWidth = renderer.getTextWidth(UI_10_FONT_ID, secondNoteLabel, EpdFontFamily::BOLD) +
                              renderer.getSpaceWidth(UI_10_FONT_ID) +
                              renderer.getTextWidth(UI_10_FONT_ID, secondNoteBody);
      maxTextWidth = std::max(maxTextWidth, secondWidth);
    }
  }

  const int optionCount = static_cast<int>(options.size());
  if (optionCount <= 0) {
    return;
  }

  constexpr int footerHeight = 56;
  const int footerSpace = showConfirmationFooter ? footerHeight : 0;
  const int maxDialogH =
      std::max(rowHeight + titleLineHeight + metrics.optionPopupTitleGap + noteHeight + innerPadding * 2 + footerSpace,
               pageHeight - metrics.optionPopupDialogSideMargin * 2);
  // Reserve the narrow scroll gutter up front. A wrapped title may reduce the
  // number of visible options, so deciding this after title layout would make
  // the draw and cached touch geometry disagree.
  const int dialogW = std::min((maxTextWidth + innerPadding * 2 + selectionHPadding * 2 + metrics.scrollBarWidth +
                                metrics.scrollBarRightOffset + selectionHPadding) *
                                   12 / 10,
                               pageWidth - metrics.optionPopupDialogSideMargin * 2);
  const int titleContentWidth = std::max(1, dialogW - innerPadding * 2);
  const int maxTitleLines =
      std::max(1, (maxDialogH - innerPadding * 2 - metrics.optionPopupTitleGap - noteHeight - rowHeight - footerSpace) /
                      titleLineHeight);
  const auto titleLines =
      renderer.wrappedText(UI_12_FONT_ID, title, titleContentWidth, maxTitleLines, EpdFontFamily::BOLD);
  const int titleHeight = static_cast<int>(titleLines.size()) * titleLineHeight;
  const int maxListHeight = std::max(
      rowHeight, maxDialogH - innerPadding * 2 - titleHeight - metrics.optionPopupTitleGap - noteHeight - footerSpace);
  const int rowStep = rowHeight + itemSpacing;
  const int maxVisibleOptions = std::max(1, std::min(optionCount, (maxListHeight + itemSpacing) / rowStep));
  const int safeSelectedIndex = std::clamp(selectedIndex, 0, optionCount - 1);
  const int centeredStart = std::clamp(safeSelectedIndex - maxVisibleOptions / 2, 0, optionCount - maxVisibleOptions);
  const int visibleStart =
      firstOptionIndex < 0 ? centeredStart : std::clamp(firstOptionIndex, 0, optionCount - maxVisibleOptions);
  const int visibleEnd = visibleStart + maxVisibleOptions;
  const int visibleCount = visibleEnd - visibleStart;
  const int listHeight = rowHeight * visibleCount + itemSpacing * (visibleCount - 1);
  const bool hasHiddenOptions = visibleCount < optionCount;
  const int scrollBarGutter =
      hasHiddenOptions ? metrics.scrollBarWidth + metrics.scrollBarRightOffset + selectionHPadding : 0;
  const int contentHeight = titleHeight + metrics.optionPopupTitleGap + noteHeight + listHeight;
  const int dialogH = contentHeight + innerPadding * 2 + footerSpace;
  const int dialogX = safe.x + (pageWidth - dialogW) / 2;
  const int dialogY = safe.y + (pageHeight - dialogH) / 2;

  const int frameThickness = metrics.popupFrameThickness;
  const int frameRadius = metrics.popupCornerRadius;

  if (frameRadius > 0) {
    renderer.fillRoundedRect(dialogX - frameThickness, dialogY - frameThickness, dialogW + frameThickness * 2,
                             dialogH + frameThickness * 2, frameRadius + frameThickness, Color::White);
    renderer.fillRoundedRect(dialogX, dialogY, dialogW, dialogH, frameRadius, Color::Black);
    renderer.fillRoundedRect(dialogX + frameThickness, dialogY + frameThickness, dialogW - frameThickness * 2,
                             dialogH - frameThickness * 2,
                             frameRadius - frameThickness > 0 ? frameRadius - frameThickness : 0, Color::White);
  } else {
    renderer.fillRect(dialogX - frameThickness, dialogY - frameThickness, dialogW + frameThickness * 2,
                      dialogH + frameThickness * 2, true);
    renderer.fillRect(dialogX, dialogY, dialogW, dialogH, false);
  }

  int y = dialogY + innerPadding;

  for (const auto& line : titleLines) {
    const int lineWidth = renderer.getTextWidth(UI_12_FONT_ID, line.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, dialogX + (dialogW - lineWidth) / 2, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += titleLineHeight;
  }

  if (metrics.optionPopupTitleSeparator || hasNote) {
    const int sepY = y + metrics.optionPopupTitleGap / 2;
    renderer.drawLine(dialogX + innerPadding, sepY, dialogX + dialogW - innerPadding, sepY, true);
  }

  y += metrics.optionPopupTitleGap;

  if (hasNote) {
    if (secondNoteLabel && secondNoteBody) {
      const auto drawNoteLine = [&](const char* label, const char* body) {
        const int labelWidth = renderer.getTextWidth(UI_10_FONT_ID, label, EpdFontFamily::BOLD);
        const int spaceWidth = renderer.getSpaceWidth(UI_10_FONT_ID);
        const int lineWidth = labelWidth + spaceWidth + renderer.getTextWidth(UI_10_FONT_ID, body);
        const int noteX = dialogX + (dialogW - lineWidth) / 2;
        renderer.drawText(UI_10_FONT_ID, noteX, y, label, true, EpdFontFamily::BOLD);
        renderer.drawText(UI_10_FONT_ID, noteX + labelWidth + spaceWidth, y, body);
        y += noteLineHeight;
      };
      drawNoteLine(noteLabel, noteBody);
      drawNoteLine(secondNoteLabel, secondNoteBody);
    } else {
      const int noteContentWidth = std::max(1, dialogW - innerPadding * 2);
      const std::string noteText = std::string(noteLabel) + " " + noteBody;
      const auto noteLines = renderer.wrappedText(UI_10_FONT_ID, noteText.c_str(), noteContentWidth, 2);
      const int labelWidth = renderer.getTextWidth(UI_10_FONT_ID, noteLabel, EpdFontFamily::BOLD);
      const int spaceWidth = renderer.getSpaceWidth(UI_10_FONT_ID);
      const std::string labelPrefix = std::string(noteLabel) + " ";
      for (size_t i = 0; i < noteLines.size(); ++i) {
        const auto& line = noteLines[i];
        if (i == 0 && (line == noteLabel || line.rfind(labelPrefix, 0) == 0)) {
          const std::string bodyLine =
              line.size() > labelPrefix.size() ? line.substr(labelPrefix.size()) : std::string();
          const int bodyWidth =
              bodyLine.empty() ? 0 : spaceWidth + renderer.getTextWidth(UI_10_FONT_ID, bodyLine.c_str());
          const int lineWidth = labelWidth + bodyWidth;
          const int noteX = dialogX + (dialogW - lineWidth) / 2;
          renderer.drawText(UI_10_FONT_ID, noteX, y, noteLabel, true, EpdFontFamily::BOLD);
          if (!bodyLine.empty()) {
            renderer.drawText(UI_10_FONT_ID, noteX + labelWidth + spaceWidth, y, bodyLine.c_str());
          }
        } else {
          const int lineWidth = renderer.getTextWidth(UI_10_FONT_ID, line.c_str());
          renderer.drawText(UI_10_FONT_ID, dialogX + (dialogW - lineWidth) / 2, y, line.c_str());
        }
        y += noteLineHeight;
      }
      y += std::max(0, 2 - static_cast<int>(noteLines.size())) * noteLineHeight;
    }

    const int separatorY = y + metrics.optionPopupTitleGap / 2;
    renderer.drawLine(dialogX + innerPadding, separatorY, dialogX + dialogW - innerPadding, separatorY, true);
    y += metrics.optionPopupTitleGap;
  }

  const int itemRectX = dialogX + innerPadding;
  const int itemRectW = std::max(1, dialogW - innerPadding * 2 - scrollBarGutter);
  const int selectionRadius = metrics.optionPopupSelectionRadius;

  if (hasHiddenOptions) {
    const int scrollBarX = dialogX + dialogW - innerPadding - metrics.scrollBarRightOffset;
    const int scrollBarHeight = std::max(metrics.scrollBarWidth, (listHeight * visibleCount) / optionCount);
    const int scrollRange = std::max(0, listHeight - scrollBarHeight);
    const int scrollSteps = std::max(1, optionCount - visibleCount);
    const int scrollBarY = y + (scrollRange * visibleStart) / scrollSteps;
    renderer.drawLine(scrollBarX, y, scrollBarX, y + listHeight, true);
    renderer.fillRect(scrollBarX - metrics.scrollBarWidth, scrollBarY, metrics.scrollBarWidth, scrollBarHeight, true);
  }

#if CROSSINK_APP_CAP_TOUCH
  if (touchActionStyle && visibleCount == 2) {
    const auto actionLayout = TouchActionButtons::vertical(Rect{itemRectX, y, itemRectW, listHeight},
                                                           static_cast<uint8_t>(visibleCount), rowHeight, itemSpacing);
    const int primaryOffset = primaryOptionIndex - visibleStart;
    const int secondaryOffset = primaryOffset == 0 ? 1 : 0;
    const char* labels[] = {options[visibleStart + primaryOffset], options[visibleStart + secondaryOffset]};
    const int selectedVisualIndex = safeSelectedIndex == primaryOptionIndex ? 0 : 1;
    TouchActionButtons::draw(renderer, actionLayout, labels, 0, saveFocused ? -1 : selectedVisualIndex, optionFontId);
  } else
#endif
  {
    for (int visibleIndex = 0; visibleIndex < visibleCount; visibleIndex++) {
      const int optionIndex = visibleStart + visibleIndex;
      const int itemY = y + visibleIndex * (rowHeight + itemSpacing);
      const bool disabled = options.isDisabled(optionIndex);
      const bool selected = !disabled && !saveFocused && optionIndex == safeSelectedIndex;
      const char* labelText = options[optionIndex];

      if (metrics.optionPopupDrawAllRows || selected) {
        Color rowColor;
        if (selected) {
          rowColor = metrics.optionPopupSelectionLight ? Color::LightGray : Color::Black;
        } else {
          rowColor = Color::White;
        }
        if (selectionRadius > 0) {
          renderer.fillRoundedRect(itemRectX, itemY, itemRectW, rowHeight, selectionRadius, rowColor);
        } else {
          renderer.fillRect(itemRectX, itemY, itemRectW, rowHeight, rowColor == Color::Black);
        }
      }

      const auto style = primaryOptionIndex == optionIndex ? EpdFontFamily::BOLD : optionStyle;
      // The dialog stops at the screen's margins: a longer label, such as a BookOrbit
      // collection's name, ends in an ellipsis instead of running over the frame.
      int textW = renderer.getTextWidth(optionFontId, labelText, style);
      std::string fitted;
      const int maxTextW = std::max(1, itemRectW - selectionHPadding * 2);
      if (textW > maxTextW) {
        fitted = renderer.truncatedText(optionFontId, labelText, maxTextW, style);
        labelText = fitted.c_str();
        textW = renderer.getTextWidth(optionFontId, labelText, style);
      }
      const int textY = itemY + (rowHeight - optionLineHeight) / 2;
      const int textX = itemRectX + (itemRectW - textW) / 2;
      // Unselected items: text is dark (invert=true means draw on white bg).
      // Selected on dark bg: text must be white (invert=false).
      // Selected on light bg: text stays dark (invert=true).
      const bool invertText = disabled || (selected ? metrics.optionPopupSelectionLight : true);
      renderer.drawText(optionFontId, textX, textY, labelText, invertText, style);
      // Mark unavailable actions without shading their row like a selection.
      if (disabled) renderer.drawLine(textX, textY + optionLineHeight / 2, textX + textW, textY + optionLineHeight / 2);
    }
  }

  if (showConfirmationFooter) {
    const int footerY = dialogY + dialogH - footerHeight;
#if CROSSINK_APP_CAP_TOUCH
    const char* leftLabel = cancelLabel ? cancelLabel : "";
#endif
    const char* rightLabel = saveLabel ? saveLabel : "";
    // Button devices already map Back to cancel, so the on-screen action can
    // use the full footer width for Save.
    renderer.drawLine(dialogX, footerY, dialogX + dialogW, footerY, true);
    const int labelY = footerY + (footerHeight - renderer.getLineHeight(UI_12_FONT_ID)) / 2;
#if CROSSINK_APP_CAP_TOUCH
    if (gpio.hasTouch()) {
      const int dividerX = dialogX + dialogW / 2;
      renderer.drawLine(dividerX, footerY, dividerX, dialogY + dialogH, true);
      if (saveFocused) renderer.fillRect(dividerX, footerY + 1, dialogX + dialogW - dividerX, footerHeight - 1, true);
      renderer.drawText(UI_12_FONT_ID, dialogX + (dialogW / 2 - renderer.getTextWidth(UI_12_FONT_ID, leftLabel)) / 2,
                        labelY, leftLabel, true, EpdFontFamily::REGULAR);
      renderer.drawText(UI_12_FONT_ID, dividerX + (dialogW / 2 - renderer.getTextWidth(UI_12_FONT_ID, rightLabel)) / 2,
                        labelY, rightLabel, !saveFocused, EpdFontFamily::BOLD);
    } else {
#endif
      if (saveFocused) renderer.fillRect(dialogX, footerY + 1, dialogW, footerHeight - 1, true);
      renderer.drawText(UI_12_FONT_ID, dialogX + (dialogW - renderer.getTextWidth(UI_12_FONT_ID, rightLabel)) / 2,
                        labelY, rightLabel, !saveFocused, EpdFontFamily::BOLD);
#if CROSSINK_APP_CAP_TOUCH
    }
#endif
  }
}

Rect fittedBitmapRect(const Bitmap& bitmap, const Rect& target) {
  if (bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0 || target.width <= 0 || target.height <= 0) {
    return target;
  }

  const float widthScale = static_cast<float>(target.width) / static_cast<float>(bitmap.getWidth());
  const float heightScale = static_cast<float>(target.height) / static_cast<float>(bitmap.getHeight());
  const float scale = std::min(1.0f, std::min(widthScale, heightScale));
  const int drawnW = std::min(target.width, std::max(1, static_cast<int>(std::ceil(bitmap.getWidth() * scale))));
  const int drawnH = std::min(target.height, std::max(1, static_cast<int>(std::ceil(bitmap.getHeight() * scale))));
  return Rect{target.x + (target.width - drawnW) / 2, target.y + (target.height - drawnH) / 2, drawnW, drawnH};
}
