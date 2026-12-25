#include "BookStatsView.h"

#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <I18n.h>

#include <algorithm>
#include <array>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/BookType.h"
#include "components/CompactHeader.h"
#include "components/TouchActionButtons.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/icons/listIcons.h"
#include "components/icons/syncIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeReadingData.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "fontIds.h"

namespace {
constexpr int kStatsButtonHintTopGap = 10;
constexpr int kStandaloneNoRtcMaxTopCardHeightDivisor = 2;
constexpr int kStandaloneNoRtcMaxVerticalOffset = 32;
constexpr int kPerBookRtcTopCardMaxExtra = 84;
// BookStatsActivity draws page dots just above the button hints, inside the last card's bottom edge.
constexpr int kPageIndicatorClearance = 14;
constexpr int kCardRuleInset = 10;
constexpr int kChartBarH = 12;

struct StatsLayout {
  int headerHeight;
  int headerDrawHeight;
  int topGap;
  int cardGap;
  int topCardTitleH;
  int topCardH;
  int globalCardH;
  int sectionTitleH;
  int sectionTitleFontId;
  int chartLabelFontId;
  int chartLabelW;
  int barH;
  int barGap;
  int chartTopPadding;
  int chartBottomPadding;
};

constexpr StatsLayout kDefaultLayout = {
    .headerHeight = 78,
    .headerDrawHeight = 67,
    .topGap = 8,
    .cardGap = 26,
    .topCardTitleH = 36,
    .topCardH = 214,
    .globalCardH = 154,
    .sectionTitleH = 34,
    .sectionTitleFontId = UI_10_FONT_ID,
    .chartLabelFontId = UI_10_FONT_ID,
    .chartLabelW = 88,
    .barH = 22,
    .barGap = 12,
    .chartTopPadding = 14,
    .chartBottomPadding = 14,
};

constexpr StatsLayout kCompactLayout = {
    .headerHeight = 67,
    .headerDrawHeight = 67,
    .topGap = 6,
    .cardGap = 8,
    .topCardTitleH = 30,
    .topCardH = 156,
    .globalCardH = 110,
    .sectionTitleH = 30,
    .sectionTitleFontId = UI_10_FONT_ID,
    .chartLabelFontId = SMALL_FONT_ID,
    .chartLabelW = 78,
    .barH = 16,
    .barGap = 8,
    .chartTopPadding = 8,
    .chartBottomPadding = 8,
};

constexpr std::array<StrId, READING_TIME_BUCKET_COUNT> TIME_BUCKET_LABELS = {
    StrId::STR_STATS_MORNING, StrId::STR_STATS_AFTERNOON, StrId::STR_STATS_EVENING, StrId::STR_STATS_NIGHT};
constexpr std::array<StrId, READING_DAY_OF_WEEK_COUNT> DAY_LABELS = {
    StrId::STR_STATS_MON, StrId::STR_STATS_TUE, StrId::STR_STATS_WED, StrId::STR_STATS_THU,
    StrId::STR_STATS_FRI, StrId::STR_STATS_SAT, StrId::STR_STATS_SUN};

const char* dayCountText(const uint16_t days) { return days == 1 ? tr(STR_STATS_DAY) : tr(STR_STATS_DAYS); }

int sectionCardHeight(const StatsLayout& layout, const int rowCount) {
  if (rowCount <= 0) {
    return layout.sectionTitleH + layout.chartTopPadding + layout.chartBottomPadding;
  }
  const int rowStride = layout.barH + layout.barGap;
  return layout.sectionTitleH + layout.chartTopPadding + layout.chartBottomPadding + layout.barH +
         (rowCount - 1) * rowStride;
}

bool shouldShowRtcBasedStats() { return halClock.isAvailable(); }

int noRtcCardBaseHeight(const StatsLayout& layout) { return layout.globalCardH; }

int statsHeaderHeight(const ThemeMetrics& metrics, const StatsLayout& layout, const MappedInputManager* mappedInput) {
  return std::min(metrics.headerHeight, layout.headerHeight + UITheme::getDisplayStatusBarHeightIncrease());
}

int statsContentHeight(const StatsLayout& layout, const int headerHeight, const bool globalPage,
                       const bool showRtcStats) {
  const int topCardH = globalPage ? layout.globalCardH : layout.topCardH;
  if (!showRtcStats) {
    return headerHeight + layout.topGap + topCardH;
  }
  const int timeOfDayH = sectionCardHeight(layout, static_cast<int>(TIME_BUCKET_LABELS.size()));
  const int dayOfWeekH = sectionCardHeight(layout, static_cast<int>(DAY_LABELS.size()));
  return headerHeight + layout.topGap + topCardH + layout.cardGap + timeOfDayH + layout.cardGap + dayOfWeekH;
}

int noRtcCombinedContentHeight(const StatsLayout& layout, const int headerHeight, const bool showAllDevicesStats) {
  const int cardBaseH = noRtcCardBaseHeight(layout);
  return headerHeight + layout.topGap + cardBaseH + layout.cardGap + layout.globalCardH +
         (showAllDevicesStats ? layout.cardGap + layout.globalCardH : 0);
}

bool statsLandscape(const GfxRenderer& renderer) {
  const auto orientation = renderer.getOrientation();
  return orientation == GfxRenderer::LandscapeClockwise || orientation == GfxRenderer::LandscapeCounterClockwise;
}

Rect statsSafeArea(const GfxRenderer& renderer, const bool showButtonHints) {
  return UITheme::getInstance().getScreenSafeArea(
      renderer, showButtonHints && UITheme::getButtonHintsReserve(renderer) > 0, false);
}

int statsAvailableHeight(const GfxRenderer& renderer, const bool showButtonHints) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return statsSafeArea(renderer, showButtonHints).height - metrics.topPadding - metrics.verticalSpacing -
         (showButtonHints && UITheme::getButtonHintsReserve(renderer) > 0 ? kStatsButtonHintTopGap : 0);
}

void drawStatsHeader(GfxRenderer& renderer, const MappedInputManager* mappedInput, const char* title,
                     const bool showButtonHints, const bool showDate = false, const bool showSyncAction = false) {
  const auto safe = statsSafeArea(renderer, showButtonHints);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect header = UITheme::getHeaderRect(renderer, CompactHeader::height(metrics), safe);
  CompactHeader::drawTitle(renderer, title, showDate, &header);
}

StatsLayout measuredStatsLayout(const GfxRenderer& renderer, StatsLayout layout, const bool showRtcStats) {
  // Chart rows must reserve the text lane, not just the thinner bar bitmap.
  layout.barH = std::max(layout.barH, renderer.getLineHeight(layout.chartLabelFontId));
  const int cellH = renderer.getLineHeight(UI_12_FONT_ID) + 4 + renderer.getLineHeight(SMALL_FONT_ID);
  layout.globalCardH = std::max(layout.globalCardH, layout.topCardTitleH + cellH * 2);
  layout.topCardH = std::max(layout.topCardH, layout.topCardTitleH + cellH * (showRtcStats ? 3 : 2));
  if (statsLandscape(renderer)) {
    layout.sectionTitleFontId = SMALL_FONT_ID;
    layout.sectionTitleH = renderer.getLineHeight(SMALL_FONT_ID) + 4;
    layout.chartLabelFontId = SMALL_FONT_ID;
    layout.barH = renderer.getLineHeight(SMALL_FONT_ID);
    layout.barGap = 0;
    layout.chartTopPadding = layout.chartBottomPadding = 4;
  }
  return layout;
}

int perBookRtcTopCardHeight(const StatsLayout& layout, const int extraHeight) {
  return layout.topCardH + std::min(extraHeight, kPerBookRtcTopCardMaxExtra);
}

int globalRtcCardHeightForPerBookRowSpacing(const StatsLayout& layout, const int perBookExtraHeight) {
  constexpr int perBookDataRowCount = 3;
  constexpr int globalDataRowCount = 2;
  const int perBookDataRowH =
      (perBookRtcTopCardHeight(layout, perBookExtraHeight) - layout.topCardTitleH) / perBookDataRowCount;
  return std::max(layout.globalCardH, layout.topCardTitleH + perBookDataRowH * globalDataRowCount);
}

// Tightens the top card's rows so the page dots clear the last card. Returns the total height reserved;
// anything the top card cannot give up comes out of the chart cards instead.
int pageIndicatorClearance(int& extraTopCardHeight, const bool showPageIndicators) {
  if (!showPageIndicators) return 0;
  extraTopCardHeight -= std::min(extraTopCardHeight, kPageIndicatorClearance);
  return kPageIndicatorClearance;
}

StatsLayout getStatsLayout(const GfxRenderer& renderer, const MappedInputManager* mappedInput, const bool globalPage,
                           const bool showButtonHints, const bool showRtcStats) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int availableHeight = statsAvailableHeight(renderer, showButtonHints);
  const auto defaultLayout = measuredStatsLayout(renderer, kDefaultLayout, showRtcStats);
  const auto compactLayout = measuredStatsLayout(renderer, kCompactLayout, showRtcStats);
  if (statsLandscape(renderer)) return compactLayout;
  const int defaultHeaderHeight = statsHeaderHeight(metrics, defaultLayout, mappedInput);
  const bool defaultFitsCurrentPage =
      statsContentHeight(defaultLayout, defaultHeaderHeight, globalPage, showRtcStats) <= availableHeight;
  const bool defaultMatchesPerBookCharts =
      !globalPage || !showRtcStats ||
      statsContentHeight(defaultLayout, defaultHeaderHeight, false, showRtcStats) <= availableHeight;
  if (defaultFitsCurrentPage && defaultMatchesPerBookCharts) {
    return defaultLayout;
  }
  return compactLayout;
}

StatsLayout getNoRtcCombinedLayout(const GfxRenderer& renderer, const MappedInputManager* mappedInput,
                                   const bool showButtonHints, const bool showAllDevicesStats) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int availableHeight = statsAvailableHeight(renderer, showButtonHints);
  const auto defaultLayout = measuredStatsLayout(renderer, kDefaultLayout, false);
  const auto compactLayout = measuredStatsLayout(renderer, kCompactLayout, false);
  if (statsLandscape(renderer)) return compactLayout;
  if (noRtcCombinedContentHeight(defaultLayout, statsHeaderHeight(metrics, defaultLayout, mappedInput),
                                 showAllDevicesStats) <= availableHeight) {
    return defaultLayout;
  }
  return compactLayout;
}

bool cachedEstimatedTimeLeft(const BookReadingStats& stats, uint32_t& seconds) {
  seconds = stats.estimatedTimeLeftSeconds;
  return seconds > 0;
}

bool estimateFinishDateFromDailyPace(const BookReadingStats& stats, const ReadingStatsDateTime& today,
                                     const uint32_t estimatedReadingSeconds, ReadingStatsDate& outDate) {
  outDate = {};
  if (!today.isValid() || !stats.startDate.isValid() || estimatedReadingSeconds == 0 ||
      stats.totalReadingSeconds == 0) {
    return false;
  }

  const uint16_t elapsedDays = readingSpanDaysElapsed(stats.startDate, today.date);
  const uint16_t readingDays = std::max<uint16_t>(1, elapsedDays);

  // Convert remaining reading time into calendar time using the book's average reading seconds per calendar day.
  const uint64_t estimatedCalendarSeconds =
      (static_cast<uint64_t>(estimatedReadingSeconds) * static_cast<uint64_t>(readingDays) * 86400ULL +
       static_cast<uint64_t>(stats.totalReadingSeconds) / 2ULL) /
      static_cast<uint64_t>(stats.totalReadingSeconds);
  if (estimatedCalendarSeconds == 0) {
    return false;
  }

  ReadingStatsDateTime estimatedFinish = today;
  addSecondsToReadingStatsDateTime(estimatedFinish,
                                   static_cast<uint32_t>(std::min<uint64_t>(estimatedCalendarSeconds, UINT32_MAX)));
  outDate = estimatedFinish.date;
  return outDate.isValid();
}

float pagesPerMinute(const uint32_t totalPagesTurned, const uint32_t totalReadingSeconds) {
  if (totalReadingSeconds <= 60) {
    return 0.0f;
  }
  return static_cast<float>(totalPagesTurned) * 60.0f / static_cast<float>(totalReadingSeconds);
}

void drawCenteredLabel(const GfxRenderer& renderer, const int fontId, const int x, const int w, const int y,
                       const char* text, const bool bold = false) {
  const auto style = bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const auto visible = renderer.truncatedText(fontId, text, std::max(1, w - 8), style);
  const int textWidth = renderer.getTextWidth(fontId, visible.c_str(), style);
  renderer.drawText(fontId, x + (w - textWidth) / 2, y, visible.c_str(), true, style);
}

// A card as on Home: a rounded outline, with a rule under its title.
void drawCardFrame(const GfxRenderer& renderer, const int x, const int y, const int w, const int h, const int titleH) {
  renderer.drawRoundedRect(x, y, w, h, 1, SelectionRing::kRadius, true);
  renderer.drawLine(x + kCardRuleInset, y + titleH, x + w - 1 - kCardRuleInset, y + titleH);
}

// The title in the book face, or in fallbackFontId when that has no letters for it.
void drawCardTitle(const GfxRenderer& renderer, const int x, const int y, const int w, const int titleH,
                   const int fallbackFontId, const char* title) {
  const int bookFontId = BookType::titleFont(renderer, BOOK_10_FONT_ID, title);
  const int fontId = bookFontId == BOOK_10_FONT_ID ? bookFontId : fallbackFontId;
  drawCenteredLabel(renderer, fontId, x + kCardRuleInset, w - 2 * kCardRuleInset,
                    y + (titleH - renderer.getLineHeight(fontId)) / 2, title, true);
}

// "5h 17m", in whole minutes read, as Home's tiles count them.
void formatCellDuration(const uint32_t seconds, char* buf, const size_t len) {
  formatCompactReadingDuration(seconds / 60 * 60, buf, len);
}

void drawStatCell(const GfxRenderer& renderer, const int x, const int w, const int y, const int h, const char* value,
                  const char* label) {
  constexpr int kValueLabelGap = 6;
  const int labelLineH = renderer.getLineHeight(SMALL_FONT_ID);
  // The largest figure the row is tall enough for, cut to the cell.
  const int maxValueH = h - labelLineH - kValueLabelGap * 2;
  const auto largest = maxValueH >= BookType::figureHeight(BookType::FigureSize::Large) ? BookType::FigureSize::Large
                       : maxValueH >= BookType::figureHeight(BookType::FigureSize::Medium)
                           ? BookType::FigureSize::Medium
                           : BookType::FigureSize::Small;
  const auto figure = BookType::fitFigure(renderer, value, w - 20, largest);
  // Every cell of a row keeps the same baseline, whatever size its own figure came to.
  const int rowFigureH = BookType::figureHeight(largest);
  const int top = y + (h - rowFigureH - kValueLabelGap - labelLineH) / 2;
  BookType::drawFigure(renderer, figure.text, x + (w - figure.width) / 2, top + rowFigureH, figure.size);
  drawCenteredLabel(renderer, SMALL_FONT_ID, x, w, top + rowFigureH + kValueLabelGap, label);
}

void drawSectionCard(const GfxRenderer& renderer, const int x, const int y, const int w, const int h, const char* title,
                     const StatsLayout& layout) {
  drawCardFrame(renderer, x, y, w, h, layout.sectionTitleH);
  drawCardTitle(renderer, x, y, w, layout.sectionTitleH, layout.sectionTitleFontId, title);
}

template <size_t N>
void drawHorizontalBars(GfxRenderer& renderer, const int x, const int y, const int w, const int h,
                        const std::array<uint32_t, N>& values, const std::array<StrId, N>& labels,
                        const StatsLayout& layout) {
  constexpr int labelLeftPadding = 10;
  constexpr int labelRightPadding = 18;
  constexpr int barLeftGap = 8;
  constexpr int rightPadding = 18;
  const uint32_t maxValue = *std::max_element(values.begin(), values.end());
  const int labelLineH = renderer.getLineHeight(layout.chartLabelFontId);
  const int rowContentH = std::max(labelLineH, layout.barH);
  const int baseContentH = layout.sectionTitleH + layout.chartTopPadding + layout.chartBottomPadding + rowContentH +
                           (static_cast<int>(N) - 1) * (rowContentH + layout.barGap);
  const int extraHeight = std::max(0, h - baseContentH);
  const int spacingSlotCount = static_cast<int>(N) + 1;
  const int extraPerSlot = spacingSlotCount > 0 ? extraHeight / spacingSlotCount : 0;
  const int extraRemainder = spacingSlotCount > 0 ? extraHeight % spacingSlotCount : 0;
  const int topPadding = layout.chartTopPadding + extraPerSlot + (extraRemainder > 0 ? 1 : 0);
  const int rowGap = layout.barGap + extraPerSlot;
  const int contentTop = y + layout.sectionTitleH + topPadding;
  const int rowStride = rowContentH + rowGap;
  int maxLabelW = 0;
  for (size_t i = 0; i < N; ++i) {
    maxLabelW = std::max(maxLabelW, renderer.getTextWidth(layout.chartLabelFontId, I18N.get(labels[i])));
  }
  const int labelColumnW = std::max(layout.chartLabelW, labelLeftPadding + maxLabelW + labelRightPadding);
  const int barX = x + labelColumnW + barLeftGap;
  const int barW = std::max(0, w - labelColumnW - barLeftGap - rightPadding);
  for (size_t i = 0; i < N; ++i) {
    const int rowTop = contentTop + static_cast<int>(i) * rowStride;
    const int labelY = rowTop + (rowContentH - labelLineH) / 2;
    const int barH = std::min(kChartBarH, layout.barH);
    const int barY = rowTop + (rowContentH - barH) / 2;
    renderer.drawText(layout.chartLabelFontId, x + labelLeftPadding, labelY, I18N.get(labels[i]));
    if (maxValue > 0 && values[i] > 0) {
      const int fillW = std::max(barH, static_cast<int>((static_cast<uint64_t>(barW) * values[i]) / maxValue));
      renderer.fillRoundedRect(barX, barY, fillW, barH, barH / 2, Color::Black);
    }
  }
}

void drawPerBookStatsCard(GfxRenderer& renderer, const int x, const int y, const int w, const int h,
                          const std::string& bookTitle, const BookReadingStats& stats, const float progressPercent,
                          const bool hasEstimatedTimeLeft, const uint32_t estimatedTimeLeftSeconds,
                          const StatsLayout& layout) {
  drawCardFrame(renderer, x, y, w, h, layout.topCardTitleH);
  drawCardTitle(renderer, x, y, w, layout.topCardTitleH, renderer.filenameFontId(UI_10_FONT_ID), bookTitle.c_str());

  const bool showRtcStats = shouldShowRtcBasedStats();
  const int thirdW = w / 3;
  const int halfW = w / 2;
  const int rowCount = showRtcStats ? 3 : 2;
  const int rowH = (h - layout.topCardTitleH) / rowCount;
  char buf[40];

  snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(stats.sessionCount));
  drawStatCell(renderer, x, thirdW, y + layout.topCardTitleH, rowH, buf, tr(STR_STATS_SESSIONS_LBL));

  formatCellDuration(stats.totalReadingSeconds, buf, sizeof(buf));
  drawStatCell(renderer, x + thirdW, thirdW, y + layout.topCardTitleH, rowH, buf, tr(STR_STATS_TIME_LBL));

  if (progressPercent >= 0.0f) {
    snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(progressPercent + 0.5f));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  drawStatCell(renderer, x + thirdW * 2, thirdW, y + layout.topCardTitleH, rowH, buf, tr(STR_STATS_PROGRESS_LBL));

  const uint32_t avgSecs = stats.sessionCount > 0 ? stats.totalReadingSeconds / stats.sessionCount : 0;
  formatCellDuration(avgSecs, buf, sizeof(buf));
  drawStatCell(renderer, x, thirdW, y + layout.topCardTitleH + rowH, rowH, buf, tr(STR_STATS_AVG_SESSION_LBL));

  uint32_t fallbackEstimateSeconds = 0;
  uint32_t cachedEstimateSeconds = 0;
  const bool hasCachedEstimate = cachedEstimatedTimeLeft(stats, cachedEstimateSeconds);
  const bool hasFallbackEstimate = stats.fallbackTimeLeft(progressPercent, fallbackEstimateSeconds);
  if (!stats.isCompleted && (hasEstimatedTimeLeft || hasCachedEstimate || hasFallbackEstimate)) {
    formatCompactReadingDuration(hasEstimatedTimeLeft ? estimatedTimeLeftSeconds
                                 : hasCachedEstimate  ? cachedEstimateSeconds
                                                      : fallbackEstimateSeconds,
                                 buf, sizeof(buf));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  drawStatCell(renderer, x + thirdW, thirdW, y + layout.topCardTitleH + rowH, rowH, buf, tr(STR_TIME_LEFT));

  snprintf(buf, sizeof(buf), "%.1f", pagesPerMinute(stats.totalPagesTurned, stats.totalReadingSeconds));
  drawStatCell(renderer, x + thirdW * 2, thirdW, y + layout.topCardTitleH + rowH, rowH, buf,
               tr(STR_STATS_PAGES_PER_MIN));

  if (!showRtcStats) {
    return;
  }

  ReadingStatsDateTime today;
  const bool hasToday = getCurrentLocalReadingStatsDateTime(today);
  const ReadingStatsDate endDate = stats.isCompleted && stats.finishedDate.isValid()
                                       ? stats.finishedDate
                                       : (hasToday ? today.date : ReadingStatsDate{});
  const bool hasDaySpan = stats.startDate.isValid() && endDate.isValid();
  const uint16_t daysReading = hasDaySpan ? readingSpanDaysElapsed(stats.startDate, endDate) : 0;
  if (hasDaySpan) {
    snprintf(buf, sizeof(buf), "%u %s", static_cast<unsigned>(daysReading), dayCountText(daysReading));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  char startedLabel[32];
  char dateBuf[24];
  formatReadingStatsShortDate(stats.startDate, dateBuf, sizeof(dateBuf));
  snprintf(startedLabel, sizeof(startedLabel), "%s %s", tr(STR_STATS_STARTED), dateBuf);
  const int startedY = y + layout.topCardTitleH + rowH * 2;
  drawStatCell(renderer, x, halfW, startedY, rowH, buf, startedLabel);

  ReadingStatsDate finishDisplayDate;
  bool finished = stats.isCompleted;
  if (finished) {
    finishDisplayDate = stats.finishedDate;
  } else if (hasToday && (hasEstimatedTimeLeft || hasCachedEstimate || hasFallbackEstimate)) {
    const uint32_t remainingReadingSeconds = hasEstimatedTimeLeft ? estimatedTimeLeftSeconds
                                             : hasCachedEstimate  ? cachedEstimateSeconds
                                                                  : fallbackEstimateSeconds;
    if (!estimateFinishDateFromDailyPace(stats, today, remainingReadingSeconds, finishDisplayDate)) {
      ReadingStatsDateTime estimatedFinish = today;
      addSecondsToReadingStatsDateTime(estimatedFinish, remainingReadingSeconds);
      finishDisplayDate = estimatedFinish.date;
    }
  }
  formatReadingStatsShortDate(finishDisplayDate, buf, sizeof(buf));
  drawStatCell(renderer, x + halfW, halfW, y + layout.topCardTitleH + rowH * 2, rowH, buf,
               finished ? tr(STR_STATS_FINISHED_DATE) : tr(STR_STATS_EST_FINISH_DATE));
}

// A day with no reading is a real zero, not "<1m".
void formatDailyDuration(const uint32_t seconds, char* buf, const size_t len) {
  if (seconds == 0) {
    snprintf(buf, len, "0m");
    return;
  }
  formatCellDuration(seconds, buf, len);
}

void drawGlobalStatsCard(GfxRenderer& renderer, const int x, const int y, const int w, const int h, const char* title,
                         const GlobalReadingStats& stats, const StatsLayout& layout,
                         const DailyReadingStats::Summary* daily = nullptr, const uint16_t* streakOverride = nullptr) {
  drawCardFrame(renderer, x, y, w, h, layout.topCardTitleH);
  const bool showRtcStats = shouldShowRtcBasedStats();
  drawCardTitle(renderer, x, y, w, layout.topCardTitleH, UI_10_FONT_ID, title);

  const int thirdW = w / 3;
  const int halfW = w / 2;
  const bool showDailyRow = showRtcStats && daily != nullptr;
  const int rowH = (h - layout.topCardTitleH) / (showDailyRow ? 3 : 2);
  char buf[40];

  snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(stats.totalSessions));
  drawStatCell(renderer, x, thirdW, y + layout.topCardTitleH, rowH, buf, tr(STR_STATS_SESSIONS_LBL));

  formatCellDuration(stats.totalReadingSeconds, buf, sizeof(buf));
  drawStatCell(renderer, x + thirdW, thirdW, y + layout.topCardTitleH, rowH, buf, tr(STR_STATS_TIME_LBL));

  snprintf(buf, sizeof(buf), "%.1f", pagesPerMinute(stats.totalPagesTurned, stats.totalReadingSeconds));
  drawStatCell(renderer, x + thirdW * 2, thirdW, y + layout.topCardTitleH, rowH, buf, tr(STR_STATS_PAGES_PER_MIN));

  const uint32_t avgSecs = stats.totalSessions > 0 ? stats.totalReadingSeconds / stats.totalSessions : 0;
  formatCellDuration(avgSecs, buf, sizeof(buf));
  if (showRtcStats) {
    drawStatCell(renderer, x, thirdW, y + layout.topCardTitleH + rowH, rowH, buf, tr(STR_STATS_AVG_SESSION_LBL));
  } else {
    drawStatCell(renderer, x, halfW, y + layout.topCardTitleH + rowH, rowH, buf, tr(STR_STATS_AVG_SESSION_LBL));
  }

  if (showRtcStats) {
    ReadingStatsDateTime today;
    const bool hasToday = getCurrentLocalReadingStatsDateTime(today);
    // The streak Home shows, when given, so the two screens never disagree on it.
    const uint16_t currentStreak = streakOverride ? *streakOverride
                                   : hasToday     ? stats.currentReadingStreak(&today.date)
                                                  : 0;
    if (currentStreak > 0) {
      snprintf(buf, sizeof(buf), "%u %s", static_cast<unsigned>(currentStreak), dayCountText(currentStreak));
    } else {
      snprintf(buf, sizeof(buf), "-");
    }
    drawStatCell(renderer, x + thirdW, thirdW, y + layout.topCardTitleH + rowH, rowH, buf,
                 tr(STR_STATS_READING_STREAK_LBL));
  }

  if (stats.completedBooks > 0) {
    snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(stats.completedBooks));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  drawStatCell(renderer, showRtcStats ? x + thirdW * 2 : x + halfW, showRtcStats ? thirdW : halfW,
               y + layout.topCardTitleH + rowH, rowH, buf, tr(STR_STATS_COMPLETED_LBL));

  if (!showDailyRow) {
    return;
  }

  const int dailyY = y + layout.topCardTitleH + rowH * 2;
  if (daily->hasToday) {
    formatDailyDuration(daily->todaySeconds, buf, sizeof(buf));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  drawStatCell(renderer, x, halfW, dailyY, rowH, buf, tr(STR_STATS_TODAY_LBL));

  if (daily->hasSevenDayAverage) {
    formatDailyDuration(daily->sevenDayAverageSeconds, buf, sizeof(buf));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  drawStatCell(renderer, x + halfW, halfW, dailyY, rowH, buf, tr(STR_STATS_SEVEN_DAY_AVG_LBL));
}

void drawDateField(const GfxRenderer& renderer, const int x, const int y, const int w, const char* text,
                   const bool selected) {
  const int h = renderer.getLineHeight(UI_12_FONT_ID) + 10;
  renderer.drawRoundedRect(x, y, w, h, selected ? 3 : 1, SelectionRing::kRadius, true);
  drawCenteredLabel(renderer, UI_12_FONT_ID, x, w, y + 5, text);
}

// Home's Year in reading figures, in the stats page's own card style: two rows of three.
void drawYearFiguresCard(GfxRenderer& renderer, const int x, const int y, const int w, const int h, const char* title,
                         const BookOrbitHomeReadingData& year, const bool fromServer, const StatsLayout& layout) {
  drawCardFrame(renderer, x, y, w, h, layout.topCardTitleH);
  drawCardTitle(renderer, x, y, w, layout.topCardTitleH, UI_10_FONT_ID, title);
  const int thirdW = w / 3;
  const int rowH = (h - layout.topCardTitleH) / 2;
  const int row1 = y + layout.topCardTitleH;
  const int row2 = row1 + rowH;
  char buf[24];

  snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(year.yearDaysRead));
  drawStatCell(renderer, x, thirdW, row1, rowH, buf, tr(STR_STATS_DAYS_READ_LBL));
  // Whole hours, rounded down, exactly as the Home tile prints them.
  BookOrbitHomeText::formatHours(year.yearMinutes / 60u, buf, sizeof(buf));
  drawStatCell(renderer, x + thirdW, thirdW, row1, rowH, buf, tr(STR_STATS_TIME_LBL));
  BookOrbitHomeText::formatHours(year.yearBestMonthMinutes / 60u, buf, sizeof(buf));
  drawStatCell(renderer, x + thirdW * 2, thirdW, row1, rowH, buf, tr(STR_STATS_BEST_MONTH_LBL));

  if (year.streak > 0) {
    snprintf(buf, sizeof(buf), "%u %s", static_cast<unsigned>(year.streak), dayCountText(year.streak));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  drawStatCell(renderer, x, thirdW, row2, rowH, buf, tr(STR_STATS_READING_STREAK_LBL));
  snprintf(buf, sizeof(buf), "%u %s", static_cast<unsigned>(year.longestStreak), dayCountText(year.longestStreak));
  drawStatCell(renderer, x + thirdW, thirdW, row2, rowH, buf, tr(STR_STATS_BEST_STREAK_LBL));
  // BookOrbit's yearly goal count; this device alone has no per-year count.
  if (fromServer) {
    snprintf(buf, sizeof(buf), "%ld", static_cast<long>(year.goalCompleted));
  } else {
    snprintf(buf, sizeof(buf), "-");
  }
  drawStatCell(renderer, x + thirdW * 2, thirdW, row2, rowH, buf, tr(STR_STATS_BOOKS_THIS_YEAR_LBL));
}

// The Home tile's heatmap: a column per week, Monday on top, the same four shades.
void drawYearHeatmapCard(GfxRenderer& renderer, const int x, const int y, const int w, const int h,
                         const BookOrbitHomeReadingData& year, const StatsLayout& layout) {
  drawSectionCard(renderer, x, y, w, h, tr(STR_HOME_YEAR_IN_READING), layout);
  constexpr int kInitialsW = 16;
  constexpr int kSidePad = 8;
  const int smallH = renderer.getLineHeight(SMALL_FONT_ID);
  const int gridW = w - 2 * kSidePad - kInitialsW;
  const int pitch = std::max(3, std::min(8, gridW / BookOrbitHomeReadingData::YEAR_WEEKS));
  const int cell = pitch - 1;
  const int weeks = std::min(BookOrbitHomeReadingData::YEAR_WEEKS, gridW / pitch);
  const int firstWeek = BookOrbitHomeReadingData::YEAR_WEEKS - weeks;
  const int gridX = x + w - kSidePad - weeks * pitch;
  const int contentH = smallH + 4 + 7 * pitch;
  const int monthsY = y + layout.sectionTitleH + std::max(4, (h - layout.sectionTitleH - contentH) / 2);
  const int gridY = monthsY + smallH + 4;

  // Month names every other month, as on Home: every month would run together.
  const char* months = tr(STR_HOME_MONTHS_SHORT);
  int previousMonth = 0;
  int monthsSeen = 0;
  for (int week = firstWeek; week < BookOrbitHomeReadingData::YEAR_WEEKS; week++) {
    ReadingStatsDate monday;
    if (!readingStatsDateFromDayIndex(year.yearFirstDay + static_cast<uint32_t>(week) * 7u, monday)) continue;
    if (monday.month == previousMonth) continue;
    previousMonth = monday.month;
    if (week == firstWeek && monday.day > 7) continue;
    if (monthsSeen++ % 2 != 0) continue;
    char token[16];
    BookOrbitHomeText::copyToken(months, monday.month - 1, token, sizeof(token));
    renderer.drawText(SMALL_FONT_ID, gridX + (week - firstWeek) * pitch, monthsY, token);
  }

  const char* initials = tr(STR_HOME_WEEKDAY_INITIALS);
  for (const int day : {0, 3, 6}) {
    char initial[5];
    BookOrbitHomeText::copyInitial(initials, day, initial, sizeof(initial));
    renderer.drawText(SMALL_FONT_ID, x + kSidePad, gridY + day * pitch + cell / 2 - smallH / 2, initial);
  }

  for (uint16_t index = static_cast<uint16_t>(firstWeek * 7); index < year.yearCellCount; index++) {
    const int cx = gridX + (index / 7 - firstWeek) * pitch;
    const int cy = gridY + (index % 7) * pitch;
    switch (year.yearLevel(index)) {
      case 0:
        renderer.drawPixel(cx + cell / 2, cy + cell / 2);
        break;
      case 1:
        renderer.fillRectDither(cx, cy, cell, cell, Color::LightGray);
        break;
      case 2:
        renderer.fillRectDither(cx, cy, cell, cell, Color::DarkGray);
        break;
      default:
        renderer.fillRect(cx, cy, cell, cell);
        break;
    }
  }
}
}  // namespace

void renderPerBookStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput, const std::string& bookTitle,
                            const BookReadingStats& stats, const float progressPercent, const bool hasEstimatedTimeLeft,
                            const uint32_t estimatedTimeLeftSeconds, const bool showButtonHints,
                            const bool showEditButton, const bool showMoreButton) {
  renderer.clearScreen();
  const bool showRtcStats = shouldShowRtcBasedStats();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& layout = getStatsLayout(renderer, mappedInput, false, showButtonHints, showRtcStats);
  drawStatsHeader(renderer, mappedInput, tr(STR_READING_STATS), showButtonHints, true);
  const auto safe = statsSafeArea(renderer, showButtonHints);
  const int cardX = safe.x + metrics.contentSidePadding;
  const int cardW = safe.width - metrics.contentSidePadding * 2;
  const int availableHeight = statsAvailableHeight(renderer, showButtonHints);
  int topCardH = layout.topCardH;
  const int headerHeight = statsHeaderHeight(metrics, layout, mappedInput);
  const auto header = UITheme::getHeaderRect(renderer, headerHeight, safe);
  int y = header.y + header.height + layout.topGap;

  if (showRtcStats && statsLandscape(renderer)) {
    // Keep every statistic visible: the main card and the two existing charts
    // share columns instead of overflowing a short landscape viewport.
    const int leftW = (cardW - layout.cardGap) / 2;
    const int chartX = cardX + leftW + layout.cardGap;
    const int chartW = cardW - leftW - layout.cardGap;
    const int timeH = sectionCardHeight(layout, static_cast<int>(TIME_BUCKET_LABELS.size()));
    const int dayH = sectionCardHeight(layout, static_cast<int>(DAY_LABELS.size()));
    const int bodyH = std::max(layout.topCardH, timeH + layout.cardGap + dayH);
    drawPerBookStatsCard(renderer, cardX, y, leftW, bodyH, bookTitle, stats, progressPercent, hasEstimatedTimeLeft,
                         estimatedTimeLeftSeconds, layout);
    drawSectionCard(renderer, chartX, y, chartW, timeH, tr(STR_STATS_TIME_OF_DAY), layout);
    drawHorizontalBars(renderer, chartX, y, chartW, timeH, stats.timeOfDaySeconds, TIME_BUCKET_LABELS, layout);
    const int dayY = y + timeH + layout.cardGap;
    drawSectionCard(renderer, chartX, dayY, chartW, dayH, tr(STR_STATS_DAY_OF_WEEK), layout);
    drawHorizontalBars(renderer, chartX, dayY, chartW, dayH, stats.dayOfWeekSeconds, DAY_LABELS, layout);
  } else if (showRtcStats) {
    const int timeOfDayH = sectionCardHeight(layout, static_cast<int>(TIME_BUCKET_LABELS.size()));
    const int dayOfWeekH = sectionCardHeight(layout, static_cast<int>(DAY_LABELS.size()));
    const int compactContentHeight =
        headerHeight + layout.topGap + layout.topCardH + layout.cardGap + timeOfDayH + layout.cardGap + dayOfWeekH;
    const int extraHeight = std::max(0, availableHeight - compactContentHeight);
    int extraTopCardHeight = std::min(extraHeight, kPerBookRtcTopCardMaxExtra);
    const int indicatorClearance = pageIndicatorClearance(extraTopCardHeight, showButtonHints);
    const int remainingExtraHeight = std::max(0, extraHeight - extraTopCardHeight - indicatorClearance);
    const int timeOfDayExtraHeight = (remainingExtraHeight * 4) / 11;
    const int dayOfWeekExtraHeight = remainingExtraHeight - timeOfDayExtraHeight;
    const int timeOfDayCardH = timeOfDayH + timeOfDayExtraHeight;
    const int dayOfWeekCardH = dayOfWeekH + dayOfWeekExtraHeight;
    topCardH += extraTopCardHeight;

    drawPerBookStatsCard(renderer, cardX, y, cardW, topCardH, bookTitle, stats, progressPercent, hasEstimatedTimeLeft,
                         estimatedTimeLeftSeconds, layout);
    y += topCardH + layout.cardGap;

    drawSectionCard(renderer, cardX, y, cardW, timeOfDayCardH, tr(STR_STATS_TIME_OF_DAY), layout);
    drawHorizontalBars(renderer, cardX, y, cardW, timeOfDayCardH, stats.timeOfDaySeconds, TIME_BUCKET_LABELS, layout);
    y += timeOfDayCardH + layout.cardGap;

    drawSectionCard(renderer, cardX, y, cardW, dayOfWeekCardH, tr(STR_STATS_DAY_OF_WEEK), layout);
    drawHorizontalBars(renderer, cardX, y, cardW, dayOfWeekCardH, stats.dayOfWeekSeconds, DAY_LABELS, layout);
  } else {
    const int compactContentHeight = headerHeight + layout.topGap + layout.topCardH;
    const int extraHeight = std::max(0, availableHeight - compactContentHeight);
    if (showButtonHints) {
      topCardH += extraHeight;
    } else {
      // The sleep-screen variant has no footer controls, so on tall portrait displays the
      // single card can balloon and create huge internal gaps between the two stat rows.
      // Cap the card growth and spend the rest as outer margin instead.
      const int maxStandaloneCardHeight =
          std::max(layout.topCardH, renderer.getScreenHeight() / kStandaloneNoRtcMaxTopCardHeightDivisor);
      topCardH = std::min(layout.topCardH + extraHeight, maxStandaloneCardHeight);
      const int unusedExtraHeight = extraHeight - (topCardH - layout.topCardH);
      y += std::min(unusedExtraHeight / 3, kStandaloneNoRtcMaxVerticalOffset);
    }
    drawPerBookStatsCard(renderer, cardX, y, cardW, topCardH, bookTitle, stats, progressPercent, hasEstimatedTimeLeft,
                         estimatedTimeLeftSeconds, layout);
  }

  if (showButtonHints && mappedInput) {
    const auto labels =
        mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_BACK)), showEditButton ? tr(STR_EDIT) : "", "",
                               showMoreButton ? tr(STR_MORE) : "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}

void renderGlobalStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput, const char* screenTitle,
                           const GlobalReadingStats& stats, const bool showButtonHints, const bool showMoreButton,
                           const DailyReadingStats::Summary* daily, const bool showSyncAction, const char* cardTitle,
                           const uint16_t* streakOverride) {
  if (cardTitle == nullptr) cardTitle = tr(STR_STATS_ALL_TIME);
  renderer.clearScreen();
  const bool showRtcStats = shouldShowRtcBasedStats();
  // With the daily row the card has three data rows, so it is sized exactly like the per-book card.
  const bool showDailyRow = showRtcStats && daily != nullptr;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& layout = getStatsLayout(renderer, mappedInput, !showDailyRow, showButtonHints, showRtcStats);
  drawStatsHeader(renderer, mappedInput, screenTitle, showButtonHints, false, showSyncAction);
  const auto safe = statsSafeArea(renderer, showButtonHints);
  const int cardX = safe.x + metrics.contentSidePadding;
  const int cardW = safe.width - metrics.contentSidePadding * 2;
  const int availableHeight = statsAvailableHeight(renderer, showButtonHints);
  int globalCardH = showDailyRow ? layout.topCardH : layout.globalCardH;
  const int headerHeight = statsHeaderHeight(metrics, layout, mappedInput);
  const auto header = UITheme::getHeaderRect(renderer, headerHeight, safe);
  int y = header.y + header.height + layout.topGap;

  if (showRtcStats && statsLandscape(renderer)) {
    // Keep every statistic visible: the main card and the two existing charts
    // share columns instead of overflowing a short landscape viewport.
    const int leftW = (cardW - layout.cardGap) / 2;
    const int chartX = cardX + leftW + layout.cardGap;
    const int chartW = cardW - leftW - layout.cardGap;
    const int timeH = sectionCardHeight(layout, static_cast<int>(TIME_BUCKET_LABELS.size()));
    const int dayH = sectionCardHeight(layout, static_cast<int>(DAY_LABELS.size()));
    const int bodyH = std::max(globalCardH, timeH + layout.cardGap + dayH);
    drawGlobalStatsCard(renderer, cardX, y, leftW, bodyH, cardTitle, stats, layout, showDailyRow ? daily : nullptr,
                        streakOverride);
    drawSectionCard(renderer, chartX, y, chartW, timeH, tr(STR_STATS_TIME_OF_DAY), layout);
    drawHorizontalBars(renderer, chartX, y, chartW, timeH, stats.timeOfDaySeconds, TIME_BUCKET_LABELS, layout);
    const int dayY = y + timeH + layout.cardGap;
    drawSectionCard(renderer, chartX, dayY, chartW, dayH, tr(STR_STATS_DAY_OF_WEEK), layout);
    drawHorizontalBars(renderer, chartX, dayY, chartW, dayH, stats.dayOfWeekSeconds, DAY_LABELS, layout);
  } else if (showRtcStats) {
    const int timeOfDayH = sectionCardHeight(layout, static_cast<int>(TIME_BUCKET_LABELS.size()));
    const int dayOfWeekH = sectionCardHeight(layout, static_cast<int>(DAY_LABELS.size()));
    const int compactContentHeight =
        headerHeight + layout.topGap + globalCardH + layout.cardGap + timeOfDayH + layout.cardGap + dayOfWeekH;
    const int extraHeight = std::max(0, availableHeight - compactContentHeight);
    int extraTopCardHeight = std::min(extraHeight, kPerBookRtcTopCardMaxExtra);
    if (!showDailyRow) {
      const int perBookCompactContentHeight =
          headerHeight + layout.topGap + layout.topCardH + layout.cardGap + timeOfDayH + layout.cardGap + dayOfWeekH;
      const int perBookExtraHeight = std::max(0, availableHeight - perBookCompactContentHeight);
      const int targetGlobalCardH = globalRtcCardHeightForPerBookRowSpacing(layout, perBookExtraHeight);
      extraTopCardHeight = std::min(extraHeight, std::max(0, targetGlobalCardH - layout.globalCardH));
    }
    const int indicatorClearance = pageIndicatorClearance(extraTopCardHeight, showButtonHints);
    const int remainingExtraHeight = std::max(0, extraHeight - extraTopCardHeight - indicatorClearance);
    const int timeOfDayExtraHeight = (remainingExtraHeight * 4) / 11;
    const int dayOfWeekExtraHeight = remainingExtraHeight - timeOfDayExtraHeight;
    const int timeOfDayCardH = timeOfDayH + timeOfDayExtraHeight;
    const int dayOfWeekCardH = dayOfWeekH + dayOfWeekExtraHeight;
    globalCardH += extraTopCardHeight;

    drawGlobalStatsCard(renderer, cardX, y, cardW, globalCardH, cardTitle, stats, layout,
                        showDailyRow ? daily : nullptr, streakOverride);
    y += globalCardH + layout.cardGap;

    drawSectionCard(renderer, cardX, y, cardW, timeOfDayCardH, tr(STR_STATS_TIME_OF_DAY), layout);
    drawHorizontalBars(renderer, cardX, y, cardW, timeOfDayCardH, stats.timeOfDaySeconds, TIME_BUCKET_LABELS, layout);
    y += timeOfDayCardH + layout.cardGap;

    drawSectionCard(renderer, cardX, y, cardW, dayOfWeekCardH, tr(STR_STATS_DAY_OF_WEEK), layout);
    drawHorizontalBars(renderer, cardX, y, cardW, dayOfWeekCardH, stats.dayOfWeekSeconds, DAY_LABELS, layout);
  } else {
    const int compactContentHeight = headerHeight + layout.topGap + layout.globalCardH;
    globalCardH += std::max(0, availableHeight - compactContentHeight);
    drawGlobalStatsCard(renderer, cardX, y, cardW, globalCardH, cardTitle, stats, layout);
  }

  if (showButtonHints && mappedInput) {
    const auto labels =
        mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_EXIT)), showSyncAction ? tr(STR_SYNC) : "",
                               mappedInput->withBackArrow(tr(STR_BACK)), showMoreButton ? tr(STR_MORE) : "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}

void renderYearStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput,
                         const BookOrbitHomeReadingData& year, const bool fromServer, const bool showButtonHints,
                         const bool showMoreButton) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& layout = getStatsLayout(renderer, mappedInput, true, showButtonHints, true);
  drawStatsHeader(renderer, mappedInput, tr(STR_STATS_LAST_12_MONTHS_SCREEN), showButtonHints);
  const auto safe = statsSafeArea(renderer, showButtonHints);
  const int cardX = safe.x + metrics.contentSidePadding;
  const int cardW = safe.width - metrics.contentSidePadding * 2;
  const int availableHeight = statsAvailableHeight(renderer, showButtonHints);
  const int headerHeight = statsHeaderHeight(metrics, layout, mappedInput);
  const auto header = UITheme::getHeaderRect(renderer, headerHeight, safe);
  const char* title = fromServer ? tr(STR_STATS_FROM_BOOKORBIT) : tr(STR_STATS_THIS_DEVICE_SCREEN);
  int y = header.y + header.height + layout.topGap;

  const int smallH = renderer.getLineHeight(SMALL_FONT_ID);
  const int heatmapH = layout.sectionTitleH + 2 * 8 + smallH + 4 + 7 * 8;
  const int dayH = sectionCardHeight(layout, static_cast<int>(DAY_LABELS.size()));
  if (statsLandscape(renderer)) {
    const int leftW = (cardW - layout.cardGap) / 2;
    const int rightX = cardX + leftW + layout.cardGap;
    const int rightW = cardW - leftW - layout.cardGap;
    drawYearFiguresCard(renderer, cardX, y, leftW, heatmapH, title, year, fromServer, layout);
    drawYearHeatmapCard(renderer, rightX, y, rightW, heatmapH, year, layout);
  } else {
    const int compactH = headerHeight + layout.topGap + layout.globalCardH + layout.cardGap + heatmapH +
                         layout.cardGap + dayH + (showButtonHints ? kPageIndicatorClearance : 0);
    const int extra = std::max(0, availableHeight - compactH);
    const int figuresH = layout.globalCardH + extra / 3;
    const int mapH = heatmapH + extra / 3;
    const int weekdaysH = dayH + extra - 2 * (extra / 3);
    drawYearFiguresCard(renderer, cardX, y, cardW, figuresH, title, year, fromServer, layout);
    y += figuresH + layout.cardGap;
    drawYearHeatmapCard(renderer, cardX, y, cardW, mapH, year, layout);
    y += mapH + layout.cardGap;
    drawSectionCard(renderer, cardX, y, cardW, weekdaysH, tr(STR_STATS_DAY_OF_WEEK), layout);
    drawHorizontalBars(renderer, cardX, y, cardW, weekdaysH, year.weekdayMinutes, DAY_LABELS, layout);
  }

  if (showButtonHints && mappedInput) {
    const auto labels =
        mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_EXIT)), "", mappedInput->withBackArrow(tr(STR_BACK)),
                               showMoreButton ? tr(STR_MORE) : "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}

void renderNoRtcCombinedStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput,
                                  const std::string& bookTitle, const BookReadingStats& bookStats,
                                  const float progressPercent, const bool hasEstimatedTimeLeft,
                                  const uint32_t estimatedTimeLeftSeconds, const GlobalReadingStats& deviceStats,
                                  const GlobalReadingStats* allDevicesStats, const bool showButtonHints,
                                  const bool showSyncAction, const bool showMoreButton) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& layout = getNoRtcCombinedLayout(renderer, mappedInput, showButtonHints, allDevicesStats != nullptr);
  drawStatsHeader(renderer, mappedInput, tr(STR_READING_STATS), showButtonHints, false, showSyncAction);
  const auto safe = statsSafeArea(renderer, showButtonHints);
  const int cardX = safe.x + metrics.contentSidePadding;
  const int cardW = safe.width - metrics.contentSidePadding * 2;
  const int availableHeight = statsAvailableHeight(renderer, showButtonHints);
  const int headerHeight = statsHeaderHeight(metrics, layout, mappedInput);
  const int compactContentHeight = noRtcCombinedContentHeight(layout, headerHeight, allDevicesStats != nullptr);
  const int extraHeight = std::max(0, availableHeight - compactContentHeight);
  const int visibleCardCount = allDevicesStats ? 3 : 2;
  const int extraPerCard = visibleCardCount > 0 ? extraHeight / visibleCardCount : 0;
  const int extraRemainder = visibleCardCount > 0 ? extraHeight % visibleCardCount : 0;
  const int perBookExtraHeight = extraPerCard + (extraRemainder > 0 ? 1 : 0);
  const int deviceExtraHeight = extraPerCard + (extraRemainder > 1 ? 1 : 0);
  const int allDevicesExtraHeight = allDevicesStats ? extraPerCard : 0;
  const int perBookCardH = noRtcCardBaseHeight(layout) + perBookExtraHeight;
  const int deviceCardH = layout.globalCardH + deviceExtraHeight;
  const int allDevicesCardH = layout.globalCardH + allDevicesExtraHeight;

  const auto header = UITheme::getHeaderRect(renderer, headerHeight, safe);
  int y = header.y + header.height + layout.topGap;
  if (statsLandscape(renderer)) {
    const int columnW = (cardW - layout.cardGap * (visibleCardCount - 1)) / visibleCardCount;
    const int cardH = std::max(layout.globalCardH, availableHeight - headerHeight - layout.topGap);
    drawPerBookStatsCard(renderer, cardX, y, columnW, cardH, bookTitle, bookStats, progressPercent,
                         hasEstimatedTimeLeft, estimatedTimeLeftSeconds, layout);
    drawGlobalStatsCard(renderer, cardX + columnW + layout.cardGap, y, columnW, cardH, tr(STR_STATS_THIS_DEVICE_SCREEN),
                        deviceStats, layout);
    if (allDevicesStats) {
      drawGlobalStatsCard(renderer, cardX + (columnW + layout.cardGap) * 2, y, columnW, cardH,
                          tr(STR_STATS_ALL_DEVICES_SCREEN), *allDevicesStats, layout);
    }
  } else {
    drawPerBookStatsCard(renderer, cardX, y, cardW, perBookCardH, bookTitle, bookStats, progressPercent,
                         hasEstimatedTimeLeft, estimatedTimeLeftSeconds, layout);
    y += perBookCardH + layout.cardGap;

    drawGlobalStatsCard(renderer, cardX, y, cardW, deviceCardH, tr(STR_STATS_THIS_DEVICE_SCREEN), deviceStats, layout);
    y += deviceCardH;

    if (allDevicesStats) {
      y += layout.cardGap;
      drawGlobalStatsCard(renderer, cardX, y, cardW, allDevicesCardH, tr(STR_STATS_ALL_DEVICES_SCREEN),
                          *allDevicesStats, layout);
    }
  }

  if (showButtonHints && mappedInput) {
    const auto labels =
        mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_BACK)), showSyncAction ? tr(STR_SYNC) : "", "",
                               showMoreButton ? tr(STR_MORE) : "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}

void renderEditBookDatesPage(GfxRenderer& renderer, const MappedInputManager* mappedInput, const std::string& bookTitle,
                             const BookReadingStats& stats, const int selectedField, const bool showButtonHints) {
  renderer.clearScreen();
  drawStatsHeader(renderer, mappedInput, tr(STR_READING_STATS), showButtonHints);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = statsSafeArea(renderer, showButtonHints);
  const int actionTotalHeight = 0;
  const int titleY =
      std::max(safe.y + 96 + UITheme::getDisplayStatusBarHeightIncrease(), safe.y + CompactHeader::contentTop(metrics));
  const int cardY = titleY + renderer.getLineHeight(UI_12_FONT_ID) + 12;
  const int contentBottom = safe.y + safe.height - metrics.verticalSpacing - actionTotalHeight -
                            (actionTotalHeight ? TouchActionButtons::kDefaultGap : 0);
  const int cardW = safe.width - 120;
  const int cardH = std::min(250, contentBottom - cardY);
  const int cardX = safe.x + (safe.width - cardW) / 2;
  const std::string visibleTitle = renderer.truncatedText(renderer.filenameFontId(UI_12_FONT_ID), bookTitle.c_str(),
                                                          safe.width - 80, EpdFontFamily::BOLD);
  drawCenteredLabel(renderer, renderer.filenameFontId(UI_12_FONT_ID), safe.x, safe.width, titleY, visibleTitle.c_str(),
                    true);
  renderer.drawRect(cardX, cardY, cardW, cardH);

  const int sectionGap = std::min(104, cardH - 126);
  const int row1Y = cardY + 66;
  const int row2Y = row1Y + sectionGap;
  const int monthW = 52;
  const int dayW = 46;
  const int yearW = 68;
  const int gap = 14;
  const int totalFieldW = monthW + gap + dayW + gap + yearW;
  const int fieldAreaW = cardW;
  const int fieldStartX = cardX + (std::max(totalFieldW, fieldAreaW) - totalFieldW) / 2;

  char monthBuf[8];
  char dayBuf[8];
  char yearBuf[8];

  drawCenteredLabel(renderer, UI_10_FONT_ID, cardX, cardW, cardY + 24, tr(STR_STATS_START_DATE), true);
  formatReadingStatsMonthToken(stats.startDate, monthBuf, sizeof(monthBuf));
  snprintf(dayBuf, sizeof(dayBuf), "%s", stats.startDate.isValid() ? "" : "-");
  if (stats.startDate.isValid()) {
    snprintf(dayBuf, sizeof(dayBuf), "%02u", static_cast<unsigned>(stats.startDate.day));
    snprintf(yearBuf, sizeof(yearBuf), "%u", static_cast<unsigned>(stats.startDate.year));
  } else {
    snprintf(dayBuf, sizeof(dayBuf), "-");
    snprintf(yearBuf, sizeof(yearBuf), "-");
  }
  drawDateField(renderer, fieldStartX, row1Y, monthW, monthBuf, selectedField == 0);
  drawDateField(renderer, fieldStartX + monthW + gap, row1Y, dayW, dayBuf, selectedField == 1);
  drawDateField(renderer, fieldStartX + monthW + gap + dayW + gap, row1Y, yearW, yearBuf, selectedField == 2);

  drawCenteredLabel(renderer, UI_10_FONT_ID, cardX, cardW, cardY + 24 + sectionGap, tr(STR_STATS_FINISHED_DATE), true);
  const bool showFinishedFields = stats.isCompleted && stats.finishedDate.isValid();
  formatReadingStatsMonthToken(showFinishedFields ? stats.finishedDate : ReadingStatsDate{}, monthBuf,
                               sizeof(monthBuf));
  if (showFinishedFields) {
    snprintf(dayBuf, sizeof(dayBuf), "%02u", static_cast<unsigned>(stats.finishedDate.day));
    snprintf(yearBuf, sizeof(yearBuf), "%u", static_cast<unsigned>(stats.finishedDate.year));
  } else {
    snprintf(dayBuf, sizeof(dayBuf), "-");
    snprintf(yearBuf, sizeof(yearBuf), "-");
  }
  drawDateField(renderer, fieldStartX, row2Y, monthW, monthBuf, selectedField == 3);
  drawDateField(renderer, fieldStartX + monthW + gap, row2Y, dayW, dayBuf, selectedField == 4);
  drawDateField(renderer, fieldStartX + monthW + gap + dayW + gap, row2Y, yearW, yearBuf, selectedField == 5);

  if (showButtonHints && mappedInput) {
    const auto labels = mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_BACK)), tr(STR_NEXT_FIELD),
                                               tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}
