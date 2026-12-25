// Series progress: the series being read, "Book 2 of 3" beside a bar of the books read, then
// its books. Only the books on the card count, ordered by their own series numbers.
#include <GfxRenderer.h>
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

constexpr int kSummaryHeight = 32;  // the count and its bar, between the name and the books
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

// The book being read in the window; -1 when the window lacks it.
int currentBook(const CardBooks& books) {
  for (int i = 0; i < books.seriesCount; i++) {
    if (books.seriesBooks[i].current) return i;
  }
  return -1;
}

// The first of `count` rows to show when `rows` fit: the book being read stays in sight, with
// the one before it above when there is room.
int firstRow(const int count, const int current, const int rows) {
  if (current < 0 || rows <= 0 || count <= rows) return 0;
  return std::max(0, std::min(current - 1, count - rows));
}

// The count over its bar in a short tile, beside it over the books' rows.
void drawSummary(const BookOrbitHomePageContext& context, const Rect& body, const bool stacked, const char* text,
                 const float fraction) {
  using FigureSize = BookType::FigureSize;
  const BookOrbitHomeTiles& tiles = context.tiles;
  if (stacked) {
    const int barY = body.y + body.height - kBarHeight - 2;
    tiles.drawFigure(Rect{body.x, body.y, body.width, barY - 10 - body.y}, text, nullptr, FigureSize::Medium);
    tiles.drawProgressBar(body.x, barY, body.width, kBarHeight, fraction);
    return;
  }
  constexpr int kFigureHeight = 24;
  constexpr int kGap = 12;
  constexpr int kMinBar = 40;
  const int barX =
      tiles.drawFigure(Rect{body.x, body.y, body.width, kFigureHeight}, text, nullptr, FigureSize::Small) + kGap;
  const int barWidth = body.x + body.width - barX;
  if (barWidth >= kMinBar) tiles.drawProgressBar(barX, body.y + 8, barWidth, kBarHeight, fraction);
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
  const int current = currentBook(books);
  const unsigned total = books.seriesTotal;
  // "Book 2 of 3": the book being read's place among the series' books on the card.
  const unsigned place = current >= 0 ? books.seriesFirst + static_cast<unsigned>(current) + 1 : 0;
  if (at.size() == Size::S1x1) {
    char value[16];
    snprintf(value, sizeof(value), "%u/%u", place > 0 ? place : static_cast<unsigned>(books.seriesRead), total);
    return tiles.drawCell(tile, &icon_home_series_24, known ? value : nullptr,
                          known ? books.series.c_str() : tr(STR_HOME_SERIES));
  }
  const Rect body =
      tiles.drawTile(tile, known ? books.series.c_str() : tr(STR_HOME_SERIES_PROGRESS), &icon_home_series_24);
  if (!known) {
    return tiles.drawNote(body, books.indexed ? tr(STR_HOME_NO_SERIES_READING) : tr(STR_HOME_OPEN_LIBRARY));
  }
  char summary[32];
  if (place > 0) {
    snprintf(summary, sizeof(summary), tr(STR_HOME_BOOK_OF_FORMAT), place, total);
  } else {
    snprintf(summary, sizeof(summary), tr(STR_HOME_OF_READ_FORMAT), static_cast<unsigned>(books.seriesRead), total);
  }
  drawSummary(context, body, at.rows < 2, summary, static_cast<float>(books.seriesRead) / static_cast<float>(total));
  if (at.rows < 2) return;
  const BookOrbitHomeTile area = booksArea(at);
  const int start = firstRow(books.seriesCount, current, BookOrbitHomeBookRows::rowsIn(area));
  const char* titles[CardBooks::kSeries] = {};
  const char* figures[CardBooks::kSeries] = {};
  for (int i = start; i < books.seriesCount; i++) {
    const CardBooks::Book& book = books.seriesBooks[i];
    titles[i - start] = book.title.c_str();
    figures[i - start] = book.current                               ? tr(STR_HOME_READING_NOW)
                         : book.state == CardBooks::State::Finished ? tr(STR_HOME_READ)
                         : book.state == CardBooks::State::Started  ? tr(STR_HOME_STARTED)
                                                                    : nullptr;
  }
  BookOrbitHomeBookRows::drawTitleRows(context, area, titles, figures, books.seriesCount - start);
}

void SeriesProgressWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                    BookOrbitHomeStops& stops) const {
  const CardBooks& books = context.model.cardBooks;
  if (books.seriesCount == 0) return;
  if (at.rows < 2 || at.size() == Size::S1x1) {
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenCardBook, CardBooks::kSeriesArg + nextUnread(books));
    return;
  }
  const BookOrbitHomeTile area = booksArea(at);
  const int start = firstRow(books.seriesCount, currentBook(books), BookOrbitHomeBookRows::rowsIn(area));
  BookOrbitHomeBookRows::addActionRows(area, Action::OpenCardBook, CardBooks::kSeriesArg + start,
                                       books.seriesCount - start, stops);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::seriesProgress() {
  static constexpr SeriesProgressWidget kWidget;
  return kWidget;
}
