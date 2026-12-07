// Next in series: the book after the current one in its series, from BookOrbit's list of it
// (BookOrbitHomeSeries) or the card's.
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

// "Mistborn #3": the series and a book's number in it, or the series alone.
void formatSeries(const std::string& series, const std::string* number, char* out, const size_t outSize) {
  if (number == nullptr || number->empty()) {
    snprintf(out, outSize, "%s", series.c_str());
  } else {
    snprintf(out, outSize, "%s #%s", series.c_str(), number->c_str());
  }
}

class NextInSeriesWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void NextInSeriesWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeModel::CurrentBook& book = model.book;
  const BookOrbitHomeModel::SeriesNext next = model.seriesNext();
  const bool inSeries = !book.series.empty();
  const bool onCard = next.path != nullptr;
  const bool known = next.title != nullptr;
  // What the tile says the next step is.
  const char* status = !inSeries          ? tr(STR_HOME_NO_SERIES)
                       : next.last        ? tr(STR_HOME_LAST_IN_SERIES)
                       : onCard           ? tr(STR_HOME_SELECT_TO_OPEN)
                       : model.hasAccount ? tr(STR_HOME_NOT_ON_CARD_CATALOG)
                                          : tr(STR_HOME_NOT_ON_CARD);
  if (at.size() == Size::S1x1) {
    char value[16] = "-";
    if (known && !next.number->empty()) {
      snprintf(value, sizeof(value), "#%s", next.number->c_str());
    } else if (onCard) {
      snprintf(value, sizeof(value), "%s", tr(STR_HOME_READY));
    }
    const char* label = next.last ? tr(STR_HOME_LAST_IN_SERIES)
                        : known   ? next.title->c_str()
                                  : tr(STR_HOME_NEXT_IN_SERIES);
    return tiles.drawCell(tile, &icon_home_series_24, value, nullptr, label);
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_NEXT_IN_SERIES), &icon_home_series_24);
  tiles.drawTileFooter(tile, status);
  if (!inSeries) return;
  const int width = tile.width - 2 * kPad;
  // The next book's number when it is known; the current one's under "Last in the series".
  char series[96];
  formatSeries(book.series, known ? next.number : next.last ? &book.seriesIndex : nullptr, series, sizeof(series));
  if (at.rows < 2) {
    tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + 37, known ? next.title->c_str() : series, width, true);
    return;
  }
  // A tall tile: the next book's title over up to three lines, then the series.
  const char* title = known ? next.title->c_str() : next.last ? tr(STR_HOME_LAST_IN_SERIES) : tr(STR_HOME_NOT_ON_CARD);
  int y = tile.y + 44;
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  for (const std::string& line : renderer.wrappedText(UI_12_FONT_ID, title, width, 3, EpdFontFamily::BOLD)) {
    renderer.drawText(UI_12_FONT_ID, tile.x + kPad, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += lineHeight;
  }
  tiles.drawFitted(UI_10_FONT_ID, tile.x + kPad, y + 8, series, width);
}

void NextInSeriesWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                  BookOrbitHomeStops& stops) const {
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeModel::SeriesNext next = model.seriesNext();
  // Not on the card: BookOrbit downloads it, with an account.
  if (next.path != nullptr || (!model.book.series.empty() && model.hasAccount && !next.last)) {
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenNextInSeries);
  }
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::nextInSeries() {
  static constexpr NextInSeriesWidget kWidget;
  return kWidget;
}
