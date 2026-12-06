// Next in series: the book after the current one in its series, on the card or not yet.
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

// "Mistborn #2": the series and where the current book stands in it.
void formatSeries(const BookOrbitHomeModel::CurrentBook& book, char* out, const size_t outSize) {
  if (book.seriesIndex.empty()) {
    snprintf(out, outSize, "%s", book.series.c_str());
  } else {
    snprintf(out, outSize, "%s #%s", book.series.c_str(), book.seriesIndex.c_str());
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
  const bool inSeries = !book.series.empty();
  const bool onCard = !book.nextPath.empty();
  // What the tile says the next step is.
  const char* status = !inSeries          ? tr(STR_HOME_NO_SERIES)
                       : onCard           ? tr(STR_HOME_SELECT_TO_OPEN)
                       : model.hasAccount ? tr(STR_HOME_NOT_ON_CARD_CATALOG)
                                          : tr(STR_HOME_NOT_ON_CARD);
  if (at.size() == Size::S1x1) {
    const char* value = onCard ? tr(STR_HOME_READY) : "-";
    return tiles.drawCell(tile, &icon_home_series_24, value, nullptr, tr(STR_HOME_NEXT_IN_SERIES));
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_NEXT_IN_SERIES), &icon_home_series_24);
  tiles.drawTileFooter(tile, status);
  if (!inSeries) return;
  const int width = tile.width - 2 * kPad;
  char series[96];
  formatSeries(book, series, sizeof(series));
  const char* title = onCard ? book.nextTitle.c_str() : tr(STR_HOME_NOT_ON_CARD);
  if (at.rows < 2) {
    tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + 37, onCard ? title : series, width, true);
    return;
  }
  // A tall tile: the next book's title over up to three lines, then the series.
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
  // Not on the card: the catalog's series, with an account to browse them.
  if (!model.book.nextPath.empty() || (!model.book.series.empty() && model.hasAccount)) {
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenNextInSeries);
  }
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::nextInSeries() {
  static constexpr NextInSeriesWidget kWidget;
  return kWidget;
}
