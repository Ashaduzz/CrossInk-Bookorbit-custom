// The minutes read on each of the last seven days.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "activities/reader/ReadingStatsUtils.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;

class WeekWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void WeekWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeReadingData& reading = context.model.reading;
  char total[16] = "0m";
  if (reading.weekTotal > 0) formatCompactReadingDuration(reading.weekTotal * 60u, total, sizeof(total));
  const Size size = at.size();
  if (size == Size::S1x1) {
    tiles.drawCell(tile, nullptr, total, tr(STR_HOME_THIS_WEEK));
    tiles.drawColumnChart(Rect{tile.x + kPad, tile.y + 10, tile.width - 2 * kPad, 24}, reading.weekMinutes.data(), 7, 6,
                          nullptr, 8);
    return;
  }
  const Rect body = tiles.drawTileWith(tile, tr(STR_HOME_THIS_WEEK), total);
  char initials[32];
  BookOrbitHomeText::copyLastSevenInitials(context.model.dayOfWeek(), initials, sizeof(initials));
  // The initials stand on the tile's last line.
  const Rect chart{body.x, body.y + 2, body.width, body.height + 2};
  if (at.rows < 2) {
    tiles.drawColumnChart(chart, reading.weekMinutes.data(), 7, 6, initials, 40);
    return;
  }
  constexpr int kAverageHeight = 32;
  tiles.drawColumnChart(Rect{chart.x, chart.y, chart.width, chart.height - kAverageHeight}, reading.weekMinutes.data(),
                        7, 6, initials, 40, true);
  char perDay[16] = "0m";
  if (reading.weekTotal > 0) formatCompactReadingDuration(reading.weekTotal * 60u / 7u, perDay, sizeof(perDay));
  const char* name = tr(STR_STATS_DAILY_AVG_LBL);
  const char* value = perDay;
  tiles.drawLedger(Rect{body.x, body.y + body.height - kAverageHeight + 6, body.width, 26}, &name, &value, 1);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::week() {
  static constexpr WeekWidget kWidget;
  return kWidget;
}
