#include "BookRows.h"

#include <algorithm>

#include "RecentBooksStore.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"

namespace BookOrbitHomeBookRows {
namespace {
using Action = BookOrbitHomeStops::Action;
using BookOrbitHomeLayout::kPad;
constexpr int kHeaderHeight = 34;
constexpr int kLineRow = 32;      // a title on one line
constexpr int kTwoLineRow = 48;   // or over two
constexpr int kTallestLine = 36;  // as far as rows spread to fill a tile
constexpr int kTallestTwoLine = 56;

bool twoLines(const BookOrbitHomeTile& at) { return at.rows >= 2 && at.columns < 4; }
int roomIn(const BookOrbitHomeTile& at) { return at.rect.height - kHeaderHeight - kPad / 2; }
}  // namespace

int rowsIn(const BookOrbitHomeTile& at) { return std::max(0, roomIn(at) / (twoLines(at) ? kTwoLineRow : kLineRow)); }

Rect rowRect(const BookOrbitHomeTile& at, const int row, const int count) {
  const Rect& tile = at.rect;
  const int shown = std::max(1, std::min(count, rowsIn(at)));
  const int height = std::min(twoLines(at) ? kTallestTwoLine : kTallestLine, roomIn(at) / shown);
  return Rect{tile.x + 4, tile.y + kHeaderHeight + row * height, tile.width - 8, height};
}

void drawRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const uint8_t* books,
              const char* const* figures, const int count) {
  const auto& recent = RECENT_BOOKS.getBooks();
  constexpr int kMaxRows = 8;
  const char* titles[kMaxRows] = {};  // null leaves a book no longer listed out
  const int shown = std::min(count, kMaxRows);
  for (int i = 0; i < shown; i++) {
    if (books[i] < recent.size()) titles[i] = BookOrbitHomeText::bookTitle(recent[books[i]]);
  }
  drawTitleRows(context, at, titles, figures, shown);
}

void drawTitleRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const char* const* titles,
                   const char* const* figures, const int count) {
  const int rows = std::min(count, rowsIn(at));
  for (int i = 0; i < rows; i++) {
    if (titles[i] == nullptr) continue;
    const Rect row = rowRect(at, i, rows);
    context.tiles.drawBookLine(Rect{at.rect.x + kPad, row.y, at.rect.width - 2 * kPad, row.height}, titles[i],
                               figures != nullptr ? figures[i] : nullptr);
  }
}

void addRowStops(const BookOrbitHomeTile& at, const uint8_t* books, const int count, BookOrbitHomeStops& stops) {
  const int rows = std::min(count, rowsIn(at));
  for (int i = 0; i < rows; i++) stops.add(rowRect(at, i, rows), 6, 0, Action::OpenRecentBook, books[i]);
}

void addActionRows(const BookOrbitHomeTile& at, const Action action, const int firstArg, const int count,
                   BookOrbitHomeStops& stops) {
  const int rows = std::min(count, rowsIn(at));
  for (int i = 0; i < rows; i++) stops.add(rowRect(at, i, rows), 6, 0, action, firstArg + i);
}

}  // namespace BookOrbitHomeBookRows
