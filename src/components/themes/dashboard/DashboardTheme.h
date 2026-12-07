#pragma once

#include <cstdint>
#include <string>

#include "RecentBooksStore.h"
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
  // One row of the out-of-book sleep screen (this fork): the latest books, one under another.
  struct ShelfBook {
    RecentBook book;
    std::string chapterTitle;
    float progressPercent = -1.0f;
    uint32_t readSeconds = 0;  // 0: not shown
    uint32_t leftSeconds = 0;  // 0: not shown
  };
  static constexpr int kShelfRows = 3;

  static Rect getSleepCoverRect(const GfxRenderer& renderer);
  // The cover size of one shelf row, for preparing its thumbnail.
  static Rect getShelfCoverRect(const GfxRenderer& renderer);

  // lastReadText: the closing page's last lines, drawn under the chapter name.
  void drawSleepScreen(const GfxRenderer& renderer, const RecentBook& book, const BookReadingStats* stats,
                       const GlobalReadingStats* globalStats, float progressPercent = -1.0f,
                       const char* currentChapterTitle = nullptr, bool inverted = false,
                       const char* lastReadText = nullptr) const;
  // Sleeping outside a book: up to kShelfRows books stacked in rows, newest first.
  void drawShelfSleepScreen(const GfxRenderer& renderer, const ShelfBook* books, int count,
                            const GlobalReadingStats* globalStats, bool inverted = false) const;
};
