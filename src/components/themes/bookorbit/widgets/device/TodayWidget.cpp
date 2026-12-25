// Today: the date, the minutes read so far today, and how the week and the streak stand.
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "activities/reader/ReadingStatsUtils.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using FigureSize = BookType::FigureSize;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeText::copyToken;

// "Sun 6 Dec", or "Today" when the clock does not know the date.
void formatToday(const BookOrbitHomeModel& model, char* out, const size_t outSize) {
  if (!model.hasToday) {
    snprintf(out, outSize, "%s", tr(STR_HOME_TODAY));
    return;
  }
  char weekday[16];
  char month[16];
  copyToken(tr(STR_HOME_WEEKDAYS_SHORT), model.dayOfWeek(), weekday, sizeof(weekday));
  copyToken(tr(STR_HOME_MONTHS_SHORT), model.today.date.month - 1, month, sizeof(month));
  snprintf(out, outSize, "%s %u %s", weekday, static_cast<unsigned>(model.today.date.day), month);
}

// A duration in minutes as the stats tiles write it.
void formatMinutes(const uint32_t minutes, char* out, const size_t outSize) {
  if (minutes == 0) {
    snprintf(out, outSize, "0m");
    return;
  }
  formatCompactReadingDuration(minutes * 60u, out, outSize);
}

class TodayWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void TodayWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeReadingData& reading = model.reading;
  char date[32];
  formatToday(model, date, sizeof(date));
  // The last of the week's seven days is today, once the clock knows it.
  const bool counted = model.showStats && model.hasToday;
  char today[16] = "";
  char week[16] = "";
  char streak[24] = "";
  if (counted) {
    formatMinutes(reading.weekMinutes[6], today, sizeof(today));
    formatMinutes(reading.weekTotal, week, sizeof(week));
    snprintf(streak, sizeof(streak), "%u %s", static_cast<unsigned>(reading.streak),
             reading.streak == 1 ? tr(STR_HOME_DAY) : tr(STR_HOME_DAYS));
  }
  const Size size = at.size();
  if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_calendar_24, counted ? today : nullptr, date);

  const Rect body = tiles.drawTile(tile, date, &icon_home_calendar_24);
  if (!counted) return tiles.drawNote(body, tr(STR_HOME_NOTHING_YET));
  const char* values[] = {today, week, streak};
  const char* labels[] = {tr(STR_HOME_READ_TODAY), tr(STR_HOME_THIS_WEEK), tr(STR_HOME_STREAK)};
  if (size == Size::S4x1) return tiles.drawFigureRow(body, values, labels, 3, FigureSize::Large);
  if (size == Size::S2x1) {
    tiles.drawFigure(body, today, tr(STR_HOME_READ_TODAY), FigureSize::Large);
    return;
  }
  constexpr int kListHeight = 64;
  if (size == Size::S2x2) {
    tiles.drawFigure(Rect{body.x, body.y, body.width, body.height - kListHeight - 14}, today, tr(STR_HOME_READ_TODAY),
                     FigureSize::Giant);
    tiles.drawLedger(Rect{body.x, body.y + body.height - kListHeight, body.width, kListHeight}, labels + 1, values + 1,
                     2);
    return;
  }
  const int half = (body.width - 28) / 2;
  tiles.drawFigure(Rect{body.x, body.y, half, body.height}, today, tr(STR_HOME_READ_TODAY), FigureSize::Giant);
  tiles.drawLedger(Rect{body.x + half + 28, body.y + body.height - kListHeight, half, kListHeight}, labels + 1,
                   values + 1, 2);
}

void TodayWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                           BookOrbitHomeStops& stops) const {
  if (context.model.showStats) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenStats);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::today() {
  static constexpr TodayWidget kWidget;
  return kWidget;
}
