// Finished this year: how many books, and the latest of them with the day each was finished.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "BookRows.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using RecentStats = BookOrbitHomeModel::RecentStats;

// The books finished this year: the server's count for its goal when that is this year's
// and higher, as it knows books finished elsewhere.
uint32_t finishedCount(const BookOrbitHomeModel& model) {
  uint32_t count = model.recentStats.finishedThisYear;
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  if (snapshot != nullptr && model.hasToday && snapshot->goalYear == model.today.date.year &&
      model.reading.goalCompleted > 0) {
    count = std::max(count, static_cast<uint32_t>(model.reading.goalCompleted));
  }
  return count;
}

class FinishedThisYearWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void FinishedThisYearWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Rect& tile = at.rect;
  if (!model.hasToday) return tiles.drawTileFrame(tile);
  const uint32_t count = finishedCount(model);
  const auto year = static_cast<unsigned>(model.today.date.year);
  if (at.size() == Size::S1x1) {
    char value[12];
    BookOrbitHomeText::formatCount(count, value, sizeof(value));
    return tiles.drawCell(tile, &icon_home_trophy_24, value, nullptr, tr(STR_HOME_THIS_YEAR));
  }
  char title[40];
  snprintf(title, sizeof(title), tr(STR_HOME_FINISHED_IN_FORMAT), static_cast<unsigned>(count), year);
  // The header's icon leaves the count and year too little room on a two-cell-wide tile.
  const bool wide = at.size() == Size::S4x1 || at.size() == Size::S4x2;
  tiles.drawTileHeader(tile, title, wide ? &icon_home_trophy_24 : nullptr);
  const RecentStats& recent = model.recentStats;
  if (recent.finishedCount == 0) {
    return tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 44, tr(STR_HOME_NOTHING_YET), tile.width - 2 * kPad);
  }
  char dates[RecentStats::kRanked][16];
  const char* figures[RecentStats::kRanked] = {};
  for (int i = 0; i < recent.finishedCount; i++) {
    char month[16];
    BookOrbitHomeText::copyToken(tr(STR_HOME_MONTHS_SHORT), recent.finishedOn[i].month - 1, month, sizeof(month));
    snprintf(dates[i], sizeof(dates[i]), "%u %s", static_cast<unsigned>(recent.finishedOn[i].day), month);
    figures[i] = dates[i];
  }
  BookOrbitHomeBookRows::drawRows(context, at, recent.finished, figures, recent.finishedCount);
}

void FinishedThisYearWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                      BookOrbitHomeStops& stops) const {
  const RecentStats& recent = context.model.recentStats;
  if (at.size() == Size::S1x1 || recent.finishedCount == 0) {
    if (context.model.data.stats != nullptr) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenStats);
    return;
  }
  BookOrbitHomeBookRows::addRowStops(at, recent.finished, recent.finishedCount, stops);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::finishedThisYear() {
  static constexpr FinishedThisYearWidget kWidget;
  return kWidget;
}
