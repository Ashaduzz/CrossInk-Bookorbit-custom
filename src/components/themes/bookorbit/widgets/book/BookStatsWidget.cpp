// Book stats: the current book's own reading time, sessions, pages, pace and start.
#include <I18n.h>

#include <cstdio>

#include "activities/reader/BookReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "components/themes/bookorbit/widgets/stats/StatsFigures.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeStatsFigures::drawFigures;
using BookOrbitHomeStatsFigures::Figures;

class BookStatsWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

// Most telling first: a cell shows the time, two cells add the time left, and so on.
void BookStatsWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel& model = context.model;
  const BookReadingStats* stats = model.data.currentBookStats;
  Figures figures;
  if (stats == nullptr || !model.hasCurrentBook()) {
    return drawFigures(context, at, tr(STR_HOME_BOOK_STATS), &icon_home_chart_24, figures);
  }
  char* time = figures.add(tr(STR_HOME_BOOK_TIME));
  snprintf(time, 16, "-");
  if (stats->totalReadingSeconds > 0) formatCompactReadingDuration(stats->totalReadingSeconds, time, 16);
  char* left = figures.add(tr(STR_HOME_TIME_LEFT));
  snprintf(left, 16, "-");
  if (stats->estimatedTimeLeftSeconds > 0) {
    formatCompactReadingDuration(stats->estimatedTimeLeftSeconds, left, 16);
    snprintf(figures.note, sizeof(figures.note), tr(STR_HOME_LEFT_FORMAT), left);
  }
  snprintf(figures.add(tr(STR_HOME_SESSIONS)), 16, "%u", static_cast<unsigned>(stats->sessionCount));
  snprintf(figures.add(tr(STR_HOME_PAGES)), 16, "%lu", static_cast<unsigned long>(stats->totalPagesTurned));
  char* pace = figures.add(tr(STR_HOME_PER_PAGE));
  snprintf(pace, 16, "-");
  if (stats->avgSecondsPerForwardPage > 0) {
    snprintf(pace, 16, "%us", static_cast<unsigned>(stats->avgSecondsPerForwardPage));
  }
  char* started = figures.add(tr(STR_HOME_STARTED));
  snprintf(started, 16, "-");
  if (stats->startDate.isValid()) {
    char month[16];
    BookOrbitHomeText::copyToken(tr(STR_HOME_MONTHS_SHORT), stats->startDate.month - 1, month, sizeof(month));
    snprintf(started, 16, "%u %s", static_cast<unsigned>(stats->startDate.day), month);
  }
  char* progress = figures.add(tr(STR_HOME_READ));
  snprintf(progress, 16, "-");
  if (model.data.currentBookProgress >= 0.0f) {
    snprintf(progress, 16, "%d%%", static_cast<int>(model.data.currentBookProgress + 0.5f));
  }
  // Lower case like the other labels: "Finished" is the Yearly goal tile's title.
  snprintf(figures.add(tr(STR_HOME_BOOKS_FINISHED)), 16, "%s", stats->isCompleted ? tr(STR_HOME_YES) : "-");
  drawFigures(context, at, tr(STR_HOME_BOOK_STATS), &icon_home_chart_24, figures);
}

void BookStatsWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  if (context.model.hasCurrentBook()) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenStats);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::bookStats() {
  static constexpr BookStatsWidget kWidget;
  return kWidget;
}
