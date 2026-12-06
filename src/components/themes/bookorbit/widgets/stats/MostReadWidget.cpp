// Most read: the recent books ranked by the time spent in them.
#include <I18n.h>

#include <cstdio>

#include "BookRows.h"
#include "RecentBooksStore.h"
#include "activities/reader/ReadingStatsUtils.h"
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

class MostReadWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void MostReadWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Rect& tile = at.rect;
  const RecentStats& recent = model.recentStats;
  char times[RecentStats::kRanked][16];
  const char* figures[RecentStats::kRanked] = {};
  for (int i = 0; i < recent.mostReadCount; i++) {
    formatCompactReadingDuration(recent.mostReadSeconds[i], times[i], sizeof(times[i]));
    figures[i] = times[i];
  }
  if (at.size() == Size::S1x1) {
    const auto& books = RECENT_BOOKS.getBooks();
    if (recent.mostReadCount == 0 || recent.mostRead[0] >= books.size()) {
      return tiles.drawCell(tile, &icon_home_clock_24, "-", nullptr, tr(STR_HOME_MOST_READ));
    }
    return tiles.drawCell(tile, &icon_home_clock_24, figures[0], nullptr,
                          BookOrbitHomeText::bookTitle(books[recent.mostRead[0]]));
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_MOST_READ), &icon_home_clock_24);
  if (recent.mostReadCount == 0) {
    return tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 44, tr(STR_HOME_NOTHING_YET), tile.width - 2 * kPad);
  }
  BookOrbitHomeBookRows::drawRows(context, at, recent.mostRead, figures, recent.mostReadCount);
}

void MostReadWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                              BookOrbitHomeStops& stops) const {
  const RecentStats& recent = context.model.recentStats;
  if (recent.mostReadCount == 0) return;
  if (at.size() == Size::S1x1) {
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenRecentBook, recent.mostRead[0]);
    return;
  }
  BookOrbitHomeBookRows::addRowStops(at, recent.mostRead, recent.mostReadCount, stops);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::mostRead() {
  static constexpr MostReadWidget kWidget;
  return kWidget;
}
