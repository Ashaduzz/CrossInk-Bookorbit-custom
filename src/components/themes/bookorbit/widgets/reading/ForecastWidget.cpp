// When the current book should be finished at the last two weeks' pace.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "activities/reader/ReadingStatsUtils.h"
#include "components/UiAppHelpers.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::heroCoverRect;
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeText::bookTitle;
using BookOrbitHomeText::copyToken;

using FigureSize = BookType::FigureSize;

// When the current book should be finished, as "12 Dec"; false without a forecast.
bool formatFinishDate(const BookOrbitHomeReadingData& reading, char* out, const size_t outSize) {
  if (!reading.hasForecast) return false;
  char month[16];
  copyToken(tr(STR_HOME_MONTHS_SHORT), reading.finishDate.month - 1, month, sizeof(month));
  snprintf(out, outSize, "%u %s", static_cast<unsigned>(reading.finishDate.day), month);
  return true;
}

// "5h 12m at 24 min/day", or "5h 12m left" where that is too wide for the caption.
void formatPace(const BookOrbitHomePageContext& context, const int width, char* out, const size_t outSize) {
  const BookOrbitHomeReadingData& reading = context.model.reading;
  char duration[16];
  formatCompactReadingDuration(reading.estimatedSecondsLeft, duration, sizeof(duration));
  snprintf(out, outSize, tr(STR_HOME_PACE_FORMAT), duration, static_cast<unsigned>(reading.dailyPaceMinutes));
  if (context.renderer.getTextWidth(SMALL_FONT_ID, out) > width) {
    snprintf(out, outSize, tr(STR_HOME_LEFT_FORMAT), duration);
  }
}

// The current book's bar from x to right, its percentage at the end, centred on centerY.
void drawCurrentProgress(const BookOrbitHomePageContext& context, const int x, const int right, const int centerY) {
  const float progress = context.model.data.currentBookProgress;
  if (!context.model.hasCurrentBook() || progress < 0.0f) return;
  char percent[8];
  snprintf(percent, sizeof(percent), "%d%%", static_cast<int>(progress + 0.5f));
  const int percentWidth = context.renderer.getTextWidth(SMALL_FONT_ID, percent);
  context.tiles.drawProgressBar(x, centerY - 4, right - x - percentWidth - 8, 8, progress / 100.0f);
  context.tiles.drawRightAligned(SMALL_FONT_ID, right, centerY - 11, percent);
}

// The date over the pace, the book's title, and its progress along the bottom.
void drawForecastBody(const BookOrbitHomePageContext& context, const Rect& body, const char* date, const char* pace) {
  const BookOrbitHomeTiles& tiles = context.tiles;
  constexpr int kDateHeight = 72;
  tiles.drawFigure(Rect{body.x, body.y, body.width, kDateHeight}, date, pace, FigureSize::Huge);
  if (!context.model.hasCurrentBook()) return;
  const int titleTop = body.y + kDateHeight + 14;
  constexpr int kProgressHeight = 22;
  const Rect title{body.x, titleTop, body.width, body.y + body.height - kProgressHeight - titleTop};
  tiles.drawBookTitle(BOOK_10_FONT_ID, title, bookTitle(context.model.data.books->front()), 2);
  drawCurrentProgress(context, body.x, body.x + body.width, body.y + body.height - kProgressHeight / 2 + 2);
}

class ForecastWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
  void addCovers(const BookOrbitHomeLayout::Grid& grid, const BookOrbitHomeTile& at,
                 BookOrbitHomeStore::CoverPlan& covers) const override;
};

void ForecastWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  char date[24];
  const bool known = formatFinishDate(model.reading, date, sizeof(date));
  const Size size = at.size();
  if (size == Size::S1x1) {
    return tiles.drawCell(tile, &icon_home_calendar_24, known ? date : nullptr, tr(STR_HOME_FINISH_BY));
  }
  // The full tile stands the current book's cover beside the rest.
  Rect rest = tile;
  if (size == Size::S4x2 && model.hasCurrentBook()) {
    const Rect slot = heroCoverRect(tile);
    tiles.drawCover(model.data.books->front(), slot, false);
    rest.x = slot.x + slot.width + 4;
    rest.width = tile.x + tile.width - rest.x;
  }
  tiles.drawTileFrame(tile);
  const Rect body = tiles.drawTileName(rest, tr(STR_HOME_FINISH_BY), &icon_home_calendar_24);
  if (!known) return tiles.drawNote(body, tr(STR_BATTERY_NOT_ENOUGH_DATA));
  char pace[48];
  formatPace(context, size == Size::S4x1 ? body.width / 2 - 14 : body.width, pace, sizeof(pace));
  if (at.rows >= 2) return drawForecastBody(context, body, date, pace);
  if (size == Size::S2x1) {
    tiles.drawFigure(body, date, pace, FigureSize::Large);
    return;
  }
  const int half = body.width / 2;
  tiles.drawFigure(Rect{body.x, body.y, half - 14, body.height}, date, pace, FigureSize::Large);
  if (!model.hasCurrentBook()) return;
  // Which book it is, over its progress.
  const int x = body.x + half;
  tiles.drawBookTitle(BOOK_10_FONT_ID, Rect{x, body.y, body.width - half, 32}, bookTitle(model.data.books->front()), 1);
  drawCurrentProgress(context, x, body.x + body.width, body.y + body.height - 11);
}

void ForecastWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                              BookOrbitHomeStops& stops) const {
  if (context.model.hasCurrentBook()) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenBook);
}

// Only the full tile has room for the current book's cover, the size of its own tile's.
void ForecastWidget::addCovers(const BookOrbitHomeLayout::Grid&, const BookOrbitHomeTile& at,
                               BookOrbitHomeStore::CoverPlan& covers) const {
  if (at.size() != Size::S4x2) return;
  const Rect cover = heroCoverRect(at.rect);
  covers.add(BookOrbitHomeStore::CoverPlan::List::CurrentBook, 1, cover.width, cover.height);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::forecast() {
  static constexpr ForecastWidget kWidget;
  return kWidget;
}
