// Next in series: the book after the current one in its series, among the books on the card
// (their own series names and numbers, through the Library index).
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
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeModel::CurrentBook& book = model.book;
  const bool inSeries = !book.series.empty();
  const bool onCard = !book.nextPath.empty();
  if (at.size() == Size::S1x1) {
    char number[16];
    snprintf(number, sizeof(number), "#%s", book.nextIndex.c_str());
    const char* value = !onCard ? nullptr : book.nextIndex.empty() ? tr(STR_HOME_READY) : number;
    return tiles.drawCell(tile, &icon_home_series_24, value,
                          onCard ? book.nextTitle.c_str() : tr(STR_HOME_NEXT_IN_SERIES));
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_NEXT_IN_SERIES), &icon_home_series_24);
  if (!inSeries) return tiles.drawNote(body, tr(STR_HOME_NO_SERIES));
  // What the next step is.
  const char* status = onCard             ? tr(STR_HOME_SELECT_TO_OPEN)
                       : model.hasAccount ? tr(STR_HOME_NOT_ON_CARD_CATALOG)
                                          : tr(STR_HOME_NOT_ON_CARD);
  tiles.drawCaption(body, status);
  // The next book's number when it is on the card.
  char series[96];
  formatSeries(book.series, onCard ? &book.nextIndex : nullptr, series, sizeof(series));
  constexpr int kCaptionRoom = 24;
  Rect area{body.x, body.y, body.width, body.height - kCaptionRoom};
  if (at.rows < 2) {
    tiles.drawBookTitle(BOOK_12_FONT_ID, area, onCard ? book.nextTitle.c_str() : series, 1);
    return;
  }
  // A tall tile: the next book's title over up to three lines, then the series.
  if (!onCard) {
    tiles.drawBookTitle(BOOK_14_FONT_ID, area, series, 3);
    return;
  }
  constexpr int kSeriesRoom = 26;
  area.height -= kSeriesRoom;
  const int y =
      tiles.drawBookTitle(at.columns >= 4 ? BOOK_14_FONT_ID : BOOK_12_FONT_ID, area, book.nextTitle.c_str(), 3);
  tiles.drawWrapped(at.columns >= 4 ? UI_10_FONT_ID : SMALL_FONT_ID,
                    Rect{body.x, y + 4, body.width, body.y + body.height - kCaptionRoom - y - 4}, series, 2);
}

void NextInSeriesWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                  BookOrbitHomeStops& stops) const {
  const BookOrbitHomeModel& model = context.model;
  // Not on the card: BookOrbit downloads it, with an account.
  if (!model.book.nextPath.empty() || (!model.book.series.empty() && model.hasAccount)) {
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenNextInSeries);
  }
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::nextInSeries() {
  static constexpr NextInSeriesWidget kWidget;
  return kWidget;
}
