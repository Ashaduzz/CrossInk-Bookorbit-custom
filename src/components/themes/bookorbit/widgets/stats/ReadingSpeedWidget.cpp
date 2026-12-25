// Reading speed: pages an hour over all reading, in the current book, and how the two compare.
#include <I18n.h>

#include <cstdio>

#include "StatsFigures.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeStatsFigures::drawFigures;
using BookOrbitHomeStatsFigures::Figures;

// Pages an hour over all reading; 0 before a minute of it.
uint32_t overallPagesAnHour(const GlobalReadingStats& stats) {
  if (stats.totalReadingSeconds < 60u) return 0;
  return static_cast<uint32_t>(static_cast<uint64_t>(stats.totalPagesTurned) * 3600u / stats.totalReadingSeconds);
}

// Pages an hour at the current book's own pace; 0 before it has one.
uint32_t bookPagesAnHour(const BookReadingStats* stats, uint32_t& millisPerPage) {
  millisPerPage = 0;
  if (stats == nullptr || stats->avgSecondsPerForwardPage == 0) return 0;
  millisPerPage = static_cast<uint32_t>(stats->avgSecondsPerForwardPage) * 1000u + stats->paceFractionMillis;
  return 3600000u / millisPerPage;
}

class ReadingSpeedWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void ReadingSpeedWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel& model = context.model;
  if (model.data.stats == nullptr) {
    return drawFigures(context, at, tr(STR_HOME_READING_SPEED), &icon_home_gauge_24, Figures{});
  }
  const uint32_t overall = overallPagesAnHour(*model.data.stats);
  uint32_t millisPerPage = 0;
  const uint32_t book = bookPagesAnHour(model.hasCurrentBook() ? model.data.currentBookStats : nullptr, millisPerPage);
  Figures figures;
  char* all = figures.add(tr(STR_HOME_PAGES_PER_HOUR));
  snprintf(all, 16, "-");
  if (overall > 0) snprintf(all, 16, "%lu", static_cast<unsigned long>(overall));
  char* current = figures.add(tr(STR_HOME_THIS_BOOK));
  snprintf(current, 16, "-");
  if (book > 0) snprintf(current, 16, "%lu", static_cast<unsigned long>(book));
  char* compared = figures.add(tr(STR_HOME_VS_USUAL));
  snprintf(compared, 16, "-");
  if (overall > 0 && book > 0) {
    const long percent = (static_cast<long>(book) - static_cast<long>(overall)) * 100 / static_cast<long>(overall);
    snprintf(compared, 16, "%+ld%%", percent);
  }
  char* perPage = figures.add(tr(STR_HOME_PER_PAGE));
  snprintf(perPage, 16, "-");
  if (millisPerPage > 0) snprintf(perPage, 16, "%lus", static_cast<unsigned long>((millisPerPage + 500u) / 1000u));
  drawFigures(context, at, tr(STR_HOME_READING_SPEED), &icon_home_gauge_24, figures);
}

void ReadingSpeedWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                  BookOrbitHomeStops& stops) const {
  if (context.model.data.stats != nullptr) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenStats);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::readingSpeed() {
  static constexpr ReadingSpeedWidget kWidget;
  return kWidget;
}
