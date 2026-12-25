// This month: the reading time so far against the whole month before, and the days read.
#include <I18n.h>

#include <cstdio>

#include "StatsFigures.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeStatsFigures::drawFigures;
using BookOrbitHomeStatsFigures::Figures;

void formatMinutes(const uint32_t minutes, char* out) {
  snprintf(out, 16, "-");
  if (minutes > 0) formatCompactReadingDuration(minutes * 60u, out, 16);
}

class ThisMonthWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

// Most telling first: a cell shows the time, two cells how far it has got toward last
// month's under it, and more add the days read and last month's own time.
void ThisMonthWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeReadingData& reading = model.reading;
  Figures figures;
  if (model.data.stats == nullptr || !model.hasToday) {
    return drawFigures(context, at, tr(STR_HOME_THIS_MONTH), &icon_home_month_24, figures);
  }
  formatMinutes(reading.monthMinutes, figures.add(tr(STR_HOME_MONTH_SO_FAR)));
  // Last month by its name: "of Nov".
  char lastMonth[16];
  BookOrbitHomeText::copyToken(tr(STR_HOME_MONTHS_SHORT), (model.today.date.month + 10) % 12, lastMonth,
                               sizeof(lastMonth));
  char shareLabel[24];
  snprintf(shareLabel, sizeof(shareLabel), tr(STR_HOME_OF_MONTH_FORMAT), lastMonth);
  char* share = figures.add(shareLabel);
  snprintf(share, 16, "-");
  if (reading.lastMonthMinutes > 0) {
    snprintf(share, 16, "%lu%%",
             static_cast<unsigned long>(static_cast<uint64_t>(reading.monthMinutes) * 100u / reading.lastMonthMinutes));
    snprintf(figures.note, sizeof(figures.note), "%s %s", share, shareLabel);
  }
  snprintf(figures.add(tr(STR_HOME_DAYS_READ)), 16, "%u", static_cast<unsigned>(reading.monthDaysRead));
  formatMinutes(reading.lastMonthMinutes, figures.add(tr(STR_HOME_LAST_MONTH)));
  drawFigures(context, at, tr(STR_HOME_THIS_MONTH), &icon_home_month_24, figures);
}

void ThisMonthWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  if (context.model.data.stats != nullptr) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenStats);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::thisMonth() {
  static constexpr ThisMonthWidget kWidget;
  return kWidget;
}
