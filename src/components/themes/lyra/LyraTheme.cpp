#include "LyraTheme.h"

#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <HalTiltSensor.h>
#include <I18n.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

#include "DeviceCapabilities.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/readingStatsIcons.h"
#include "fontIds.h"

// Internal constants
namespace {
constexpr int hPaddingInSelection = 8;
constexpr int cornerRadius = 6;
constexpr int topHintButtonY = 345;
constexpr int maxListValueWidth = 240;
constexpr uint32_t mainMenuIconSize = 32;
constexpr uint32_t listIconSize = 24;

int centeredRowY(const int rowY, const int rowHeight, const int contentHeight) {
  return rowY + std::max(0, rowHeight - contentHeight) / 2;
}

}  // namespace

const freeink::Icon* LyraTheme::iconForName(UIIcon icon, uint32_t size) {
  if (size == 24) {
    switch (icon) {
      case UIIcon::Folder:
        return &icon_folder_24;
      case UIIcon::Text:
        return &icon_file_text_24;
      case UIIcon::Image:
        return &icon_image_24;
      case UIIcon::Book:
        return &icon_book_marked_24;
      case UIIcon::File:
        return &icon_file_24;
      case UIIcon::Library:
        return &icon_landmark_24;
      case UIIcon::Opds:
        return &icon_lyra_library_24;
      case UIIcon::Plugins:
        return &icon_puzzle_24;
      default:
        return nullptr;
    }
  } else if (size == 32) {
    switch (icon) {
      case UIIcon::Chart:
        return &icon_reading_stats_32;
      case UIIcon::Folder:
        return &icon_folder_32;
      case UIIcon::Book:
        return &icon_book_marked_32;
      case UIIcon::Recent:
        return &icon_history_32;
      case UIIcon::Settings:
        return &icon_lyra_settings_32;
      case UIIcon::Transfer:
        return &icon_lyra_transfer_32;
      case UIIcon::Library:
        return &icon_landmark_32;
      case UIIcon::Opds:
        return &icon_lyra_library_32;
      case UIIcon::Plugins:
        return &icon_puzzle_32;
      case UIIcon::Wifi:
        return &icon_wifi_32;
      case UIIcon::Hotspot:
        return &icon_radio_tower_32;
      default:
        return nullptr;
    }
  }
  return nullptr;
}

void LyraTheme::drawSubHeader(const GfxRenderer& renderer, Rect rect, const char* label, const char* rightLabel) const {
  int currentX = rect.x + LyraMetrics::values.contentSidePadding;
  int rightSpace = LyraMetrics::values.contentSidePadding;
  if (rightLabel) {
    auto truncatedRightLabel =
        renderer.truncatedText(SMALL_FONT_ID, rightLabel, maxListValueWidth, EpdFontFamily::REGULAR);
    int rightLabelWidth = renderer.getTextWidth(SMALL_FONT_ID, truncatedRightLabel.c_str());
    renderer.drawText(SMALL_FONT_ID, rect.x + rect.width - LyraMetrics::values.contentSidePadding - rightLabelWidth,
                      rect.y + 7, truncatedRightLabel.c_str());
    rightSpace += rightLabelWidth + hPaddingInSelection;
  }

  auto truncatedLabel = renderer.truncatedText(
      UI_10_FONT_ID, label, rect.width - LyraMetrics::values.contentSidePadding - rightSpace, EpdFontFamily::REGULAR);
  renderer.drawText(UI_10_FONT_ID, currentX, rect.y + 6, truncatedLabel.c_str(), true, EpdFontFamily::REGULAR);

  renderer.drawLine(rect.x, rect.y + rect.height - 1, rect.x + rect.width - 1, rect.y + rect.height - 1, true);
}

int LyraTheme::getListRowStep(bool hasSubtitle, const int rowHeightScale) const {
  const int rowScale = std::max(1, rowHeightScale);
  int rowHeight =
      ((hasSubtitle) ? LyraMetrics::values.listWithSubtitleRowHeight : LyraMetrics::values.listRowHeight) * rowScale;
  return rowHeight;
}

int LyraTheme::getListPageItems(int contentHeight, bool hasSubtitle, const int rowHeightScale) const {
  const int rowStep = getListRowStep(hasSubtitle, rowHeightScale);
  if (rowStep <= 0) return 1;
  return std::max(1, contentHeight / rowStep);
}

void LyraTheme::drawList(const GfxRenderer& renderer, Rect rect, int itemCount, int selectedIndex,
                         const std::function<std::string(int index)>& rowTitle,
                         const std::function<std::string(int index)>& rowSubtitle,
                         const std::function<UIIcon(int index)>& rowIcon,
                         const std::function<std::string(int index)>& rowValue, bool highlightValue,
                         const std::function<bool(int index)>& rowDimmed,
                         const std::function<bool(int index)>& isHeader, const int rowHeightScale,
                         const bool showSelection, const int totalItemCount) const {
  drawListWithMetrics(renderer, rect, itemCount, selectedIndex, rowTitle, rowSubtitle, rowIcon, rowValue,
                      highlightValue, rowDimmed, isHeader, LyraMetrics::values, false, rowHeightScale, showSelection,
                      totalItemCount);
}

void LyraTheme::drawListWithMetrics(const GfxRenderer& renderer, Rect rect, int itemCount, int selectedIndex,
                                    const std::function<std::string(int index)>& rowTitle,
                                    const std::function<std::string(int index)>& rowSubtitle,
                                    const std::function<UIIcon(int index)>& rowIcon,
                                    const std::function<std::string(int index)>& rowValue, bool highlightValue,
                                    const std::function<bool(int index)>& rowDimmed,
                                    const std::function<bool(int index)>& isHeader, const ThemeMetrics& metrics,
                                    const bool invertSelectedRows, const int rowHeightScale, const bool showSelection,
                                    const int totalItemCount) const {
  const int rowScale = std::max(1, rowHeightScale);
  int rowHeight = ((rowSubtitle != nullptr) ? metrics.listWithSubtitleRowHeight : metrics.listRowHeight) * rowScale;
  if (itemCount <= 0) return;
  const auto isHeaderRow = [&isHeader](int index) { return isHeader != nullptr && isHeader(index); };
  const int sectionHeaderTopPadding = halTiltSensor.isAvailable() ? 10 : 20;
  constexpr int sectionHeaderFontId = UI_10_FONT_ID;
  constexpr int sectionHeaderUnderlineGap = 4;
  const int sectionHeaderLineHeight = renderer.getLineHeight(sectionHeaderFontId);
  const int sectionHeaderRowHeight = sectionHeaderLineHeight + sectionHeaderUnderlineGap;
  const auto visualRowHeight = [&](int index) { return isHeaderRow(index) ? sectionHeaderRowHeight : rowHeight; };
  int totalContentHeight = 0;
  for (int i = 0; i < itemCount; ++i) {
    if (i > 0 && isHeaderRow(i)) totalContentHeight += sectionHeaderTopPadding;
    totalContentHeight += visualRowHeight(i);
  }
  // The scroll indicator reflects the full listing when the caller knows it is
  // longer than what is loaded its size and position are then right on the
  // first draw and stable as further pages append.
  const int scrollItemCount = std::max(itemCount, totalItemCount);
  const bool contentFits = totalContentHeight <= rect.height && scrollItemCount <= itemCount;
  int pageItems = contentFits ? itemCount : (rowHeight > 0 ? std::max(1, rect.height / rowHeight) : 1);

  const int totalPages = (scrollItemCount + pageItems - 1) / pageItems;
  if (!contentFits && totalPages > 1) {
    const int scrollAreaHeight = rect.height;

    // Draw scroll bar
    const int scrollBarHeight = std::max(1, (scrollAreaHeight * pageItems) / scrollItemCount);
    const int currentPage = selectedIndex / pageItems;
    const int scrollBarY = rect.y + ((scrollAreaHeight - scrollBarHeight) * currentPage) / (totalPages - 1);
    const int scrollBarX = rect.x + rect.width - metrics.scrollBarRightOffset;
    renderer.drawLine(scrollBarX, rect.y, scrollBarX, rect.y + scrollAreaHeight, true);
    renderer.fillRect(scrollBarX - metrics.scrollBarWidth, scrollBarY, metrics.scrollBarWidth, scrollBarHeight, true);
  }

  // Draw selection (skip header rows)
  int contentWidth = rect.width - (totalPages > 1 ? (metrics.scrollBarWidth + metrics.scrollBarRightOffset) : 1);
  const auto pageStartIndex = selectedIndex / pageItems * pageItems;
  if (showSelection && selectedIndex >= 0 && !isHeaderRow(selectedIndex)) {
    int selY = rect.y;
    for (int j = pageStartIndex; j < selectedIndex; j++) {
      selY += visualRowHeight(j);
      if (isHeaderRow(j + 1)) selY += sectionHeaderTopPadding;
    }
    renderer.fillRoundedRect(rect.x + metrics.contentSidePadding, selY, contentWidth - metrics.contentSidePadding * 2,
                             rowHeight, cornerRadius, invertSelectedRows ? Color::Black : Color::LightGray);
  }

  int textX = rect.x + metrics.contentSidePadding + hPaddingInSelection;
  int textWidth = contentWidth - metrics.contentSidePadding * 2 - hPaddingInSelection * 2;
  uint32_t iconSize;
  if (rowIcon != nullptr) {
    iconSize = (rowSubtitle != nullptr) ? mainMenuIconSize : listIconSize;
    textX += iconSize + hPaddingInSelection;
    textWidth -= iconSize + hPaddingInSelection;
  }

  const int titleLineHeight = renderer.getLineHeight(UI_10_FONT_ID);

  // Draw all items using a running Y to accommodate variable-height section headers.
  int currentY = rect.y;
  for (int i = pageStartIndex; i < itemCount && i < pageStartIndex + pageItems; i++) {
    if (i > pageStartIndex && isHeaderRow(i)) currentY += sectionHeaderTopPadding;
    const int itemY = currentY;
    const int currentRowHeight = visualRowHeight(i);
    currentY += currentRowHeight;
    const bool selectedRow = showSelection && i == selectedIndex;
    const bool foreground = !(invertSelectedRows && selectedRow);

    if (isHeaderRow(i)) {
      // Section header: bold uppercase label + divider line below
      std::string label = rowTitle(i);
      std::transform(label.begin(), label.end(), label.begin(),
                     [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
      auto truncated = renderer.truncatedText(sectionHeaderFontId, label.c_str(),
                                              contentWidth - metrics.contentSidePadding * 2, EpdFontFamily::BOLD);
      const int headerTextY = itemY;
      renderer.drawText(sectionHeaderFontId, rect.x + metrics.contentSidePadding, headerTextY, truncated.c_str(), true,
                        EpdFontFamily::BOLD);
      renderer.drawLine(rect.x, itemY + currentRowHeight - 1, rect.x + contentWidth, itemY + currentRowHeight - 1,
                        true);
      continue;
    }
    TouchRegistry::getInstance().add(Rect{rect.x, itemY, contentWidth, currentRowHeight}, i, TouchRegistry::Item);

    int rowTextWidth = textWidth;

    // Draw name
    int valueWidth = 0;
    std::string valueText = "";
    if (rowValue != nullptr) {
      valueText = rowValue(i);
      if (!valueText.empty()) {
        valueText = renderer.truncatedText(UI_10_FONT_ID, valueText.c_str(), maxListValueWidth);
        valueWidth = renderer.getTextWidth(UI_10_FONT_ID, valueText.c_str()) + hPaddingInSelection;
        rowTextWidth -= valueWidth;
      }
    }

    auto itemName = rowTitle(i);
    auto item = renderer.truncatedText(UI_10_FONT_ID, itemName.c_str(), rowTextWidth);
    // Per row, not per list: a row whose subtitle is empty centers its title in
    // the tall row instead of leaving the subtitle's blank line under it.
    std::string subtitleText;
    if (rowSubtitle != nullptr) subtitleText = rowSubtitle(i);
    const int titleY = !subtitleText.empty() ? itemY + 7 : centeredRowY(itemY, currentRowHeight, titleLineHeight);
    renderer.drawText(UI_10_FONT_ID, textX, titleY, item.c_str(), foreground);

    // Apply checkerboard dither to create gray text effect for dimmed items
    if (rowDimmed && rowDimmed(i) && !selectedRow) {
      const int titleWidth = renderer.getTextWidth(UI_10_FONT_ID, item.c_str());
      for (int py = titleY; py < titleY + titleLineHeight; py++)
        for (int px = textX; px < textX + titleWidth; px++)
          if ((px + py) % 2 == 0) renderer.drawPixel(px, py, false);
    }

    if (rowIcon != nullptr) {
      UIIcon icon = rowIcon(i);
      const freeink::Icon* iconBitmap = iconForName(icon, iconSize);
      if (iconBitmap != nullptr) {
        const int iconX = rect.x + metrics.contentSidePadding + hPaddingInSelection;
        const int iconY =
            !subtitleText.empty() ? itemY + 16 : centeredRowY(itemY, currentRowHeight, static_cast<int>(iconSize));
        if (invertSelectedRows && selectedRow) {
          drawLucideIcon(renderer, *iconBitmap, iconX, iconY, false);
        } else {
          drawLucideIcon(renderer, *iconBitmap, iconX, iconY);
        }
      }
    }

    if (!subtitleText.empty()) {
      auto subtitle = renderer.truncatedText(SMALL_FONT_ID, subtitleText.c_str(), rowTextWidth);
      renderer.drawText(SMALL_FONT_ID, textX, itemY + 30, subtitle.c_str(), foreground);
    }

    // Draw value
    if (!valueText.empty()) {
      if (selectedRow && highlightValue) {
        renderer.fillRoundedRect(rect.x + contentWidth - metrics.contentSidePadding - hPaddingInSelection - valueWidth,
                                 itemY, valueWidth + hPaddingInSelection, rowHeight, cornerRadius, Color::Black);
      }

      const int valueY = rowSubtitle != nullptr ? itemY + 16 : centeredRowY(itemY, currentRowHeight, titleLineHeight);
      const bool valueForeground = invertSelectedRows ? !selectedRow : !(selectedRow && highlightValue);
      renderer.drawText(UI_10_FONT_ID, rect.x + contentWidth - metrics.contentSidePadding - valueWidth, valueY,
                        valueText.c_str(), valueForeground);
    }
  }
}

void LyraTheme::drawSideButtonHints(const GfxRenderer& renderer, const char* topBtn, const char* bottomBtn) const {
  if (gpio.hasTouch()) return;

  const int screenWidth = renderer.getScreenWidth();
  constexpr int buttonWidth = LyraMetrics::values.sideButtonHintsWidth;  // Width on screen (height when rotated)
  constexpr int buttonHeight = 78;                                       // Height on screen (width when rotated)
  const int buttonMargin = UITheme::getHintSafeX(renderer, 0, buttonWidth);

  if (deviceHasEdgeSideButtons(gpio)) {
    // Edge-button layout (X3, X4 Pro): Up on left side, Down on right side, positioned higher
    constexpr int x3ButtonY = 155;

    if (topBtn != nullptr && topBtn[0] != '\0') {
      renderer.drawRoundedRect(buttonMargin, x3ButtonY, buttonWidth, buttonHeight, 1, cornerRadius, false, true, false,
                               true, true);
      const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, topBtn);
      renderer.drawTextRotated90CW(SMALL_FONT_ID, buttonMargin, x3ButtonY + (buttonHeight + textWidth) / 2, topBtn);
    }

    if (bottomBtn != nullptr && bottomBtn[0] != '\0') {
      const int rightX = UITheme::getHintSafeX(renderer, screenWidth - buttonWidth, buttonWidth);
      renderer.drawRoundedRect(rightX, x3ButtonY, buttonWidth, buttonHeight, 1, cornerRadius, true, false, true, false,
                               true);
      const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, bottomBtn);
      renderer.drawTextRotated90CW(SMALL_FONT_ID, rightX, x3ButtonY + (buttonHeight + textWidth) / 2, bottomBtn);
    }
  } else {
    // X4 layout: Both buttons stacked on right side
    const auto insets = renderer.getViewableInsets().rotated(static_cast<unsigned>(renderer.getOrientation()));
    const int stackTop = std::clamp(topHintButtonY, static_cast<int>(insets.edges[0]),
                                    std::max(static_cast<int>(insets.edges[0]),
                                             renderer.getScreenHeight() - insets.edges[2] - 2 * buttonHeight - 5));
    const char* labels[] = {topBtn, bottomBtn};
    const int x = UITheme::getHintSafeX(renderer, screenWidth - buttonWidth, buttonWidth);

    if (topBtn != nullptr && topBtn[0] != '\0') {
      renderer.drawRoundedRect(x, stackTop, buttonWidth, buttonHeight, 1, cornerRadius, true, false, true, false, true);
    }

    if (bottomBtn != nullptr && bottomBtn[0] != '\0') {
      renderer.drawRoundedRect(x, stackTop + buttonHeight + 5, buttonWidth, buttonHeight, 1, cornerRadius, true, false,
                               true, false, true);
    }

    for (int i = 0; i < 2; i++) {
      if (labels[i] != nullptr && labels[i][0] != '\0') {
        const int y = stackTop + (i * buttonHeight) + 5;
        const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, labels[i]);
        renderer.drawTextRotated90CW(SMALL_FONT_ID, x, y + (buttonHeight + textWidth) / 2, labels[i]);
      }
    }
  }
}
