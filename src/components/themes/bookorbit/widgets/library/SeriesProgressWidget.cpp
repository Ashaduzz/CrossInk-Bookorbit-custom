// Series progress: the series being read, "3 of 7 read" over a bar, then its books.
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "components/themes/bookorbit/widgets/stats/BookRows.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using CardBooks = BookOrbitHomeCardBooks;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

constexpr int kSummaryHeight = 40;  // the count and its bar, between the header and the books
constexpr int kBarHeight = 10;

// The books' rows sit under the count and its bar.
BookOrbitHomeTile booksArea(const BookOrbitHomeTile& at) {
  BookOrbitHomeTile area = at;
  area.rect.y += kSummaryHeight;
  area.rect.height -= kSummaryHeight;
  return area;
}

// The first book of the window not read yet: where the series goes on.
int nextUnread(const CardBooks& books) {
  const CardBooks::Book* end = books.seriesBooks + books.seriesCount;
  const CardBooks::Book* next = std::find_if(
      books.seriesBooks, end, [](const CardBooks::Book& book) { return book.state != CardBooks::State::Finished; });
  return next != end ? static_cast<int>(next - books.seriesBooks) : 0;
}

class SeriesProgressWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void SeriesProgressWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const CardBooks& books = context.model.cardBooks;
  const bool known = books.indexed && !books.series.empty() && books.seriesTotal > 0;
  if (at.size() == Size::S1x1) {
    char value[16] = "-";
    if (known) {
      snprintf(value, sizeof(value), "%u/%u", static_cast<unsigned>(books.seriesRead),
               static_cast<unsigned>(books.seriesTotal));
    }
    return tiles.drawCell(tile, &icon_home_series_24, value, nullptr, known ? books.series.c_str() : tr(STR_HOME_READ));
  }
  tiles.drawTileHeader(tile, known ? books.series.c_str() : tr(STR_HOME_SERIES_PROGRESS), &icon_home_series_24);
  const int width = tile.width - 2 * kPad;
  if (!known) {
    const char* why = !books.indexed ? tr(STR_HOME_OPEN_LIBRARY) : tr(STR_HOME_NO_SERIES_READING);
    return tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 44, why, width);
  }
  char read[32];
  snprintf(read, sizeof(read), tr(STR_HOME_OF_READ_FORMAT), static_cast<unsigned>(books.seriesRead),
           static_cast<unsigned>(books.seriesTotal));
  const int textY = tile.y + 36;
  tiles.drawFitted(UI_10_FONT_ID, tile.x + kPad, textY, read, width / 2, true);
  const float fraction = static_cast<float>(books.seriesRead) / static_cast<float>(books.seriesTotal);
  const int barX = tile.x + kPad + width / 2;
  tiles.drawProgressBar(barX, textY + 6, tile.x + tile.width - kPad - barX, kBarHeight, fraction);
  if (at.rows < 2) return;
  const char* titles[CardBooks::kSeries] = {};
  const char* figures[CardBooks::kSeries] = {};
  bool bold[CardBooks::kSeries] = {};
  for (int i = 0; i < books.seriesCount; i++) {
    const CardBooks::Book& book = books.seriesBooks[i];
    titles[i] = book.title.c_str();
    figures[i] = book.state == CardBooks::State::Finished  ? tr(STR_HOME_READ)
                 : book.state == CardBooks::State::Started ? tr(STR_HOME_STARTED)
                                                           : nullptr;
    bold[i] = book.current;
  }
  BookOrbitHomeBookRows::drawTitleRows(context, booksArea(at), titles, figures, books.seriesCount, bold);
}

void SeriesProgressWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                    BookOrbitHomeStops& stops) const {
  const CardBooks& books = context.model.cardBooks;
  if (books.seriesCount == 0) return;
  if (at.rows < 2 || at.size() == Size::S1x1) {
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenCardBook, CardBooks::kSeriesArg + nextUnread(books));
    return;
  }
  BookOrbitHomeBookRows::addActionRows(booksArea(at), Action::OpenCardBook, CardBooks::kSeriesArg, books.seriesCount,
                                       stops);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::seriesProgress() {
  static constexpr SeriesProgressWidget kWidget;
  return kWidget;
}
