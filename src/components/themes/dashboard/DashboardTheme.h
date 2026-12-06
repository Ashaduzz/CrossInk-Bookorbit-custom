#pragma once

#include <cstdint>

#include "components/themes/minimal/MinimalTheme.h"

namespace DashboardMetrics {
// Space above the sleep screen's artwork, as the Dashboard Home theme had above its cover.
constexpr int sleepTopPadding = 50;
constexpr int coverImageWidth = 296;
constexpr int coverImageHeight = 444;
}  // namespace DashboardMetrics

// The Dashboard sleep screen (Sleep Screen setting). Its Home theme is gone; only the
// sleep artwork is drawn here.
class DashboardTheme : public MinimalTheme {
 public:
  static Rect getSleepCoverRect(const GfxRenderer& renderer);

  void drawSleepScreen(const GfxRenderer& renderer, const RecentBook& book, const BookReadingStats* stats,
                       const GlobalReadingStats* globalStats, float progressPercent = -1.0f,
                       const char* currentChapterTitle = nullptr, bool inverted = false) const;
};
