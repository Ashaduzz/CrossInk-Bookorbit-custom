#include "BookRows.h"

#include <GfxRenderer.h>

#include <algorithm>

#include "RecentBooksStore.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "fontIds.h"

namespace BookOrbitHomeBookRows {
namespace {
using Action = BookOrbitHomeStops::Action;
using BookOrbitHomeLayout::kPad;
constexpr int kHeaderHeight = 34;
}  // namespace

int rowsIn(const BookOrbitHomeTile& at) {
  return std::max(0, (at.rect.height - kHeaderHeight - kPad / 2) / kRowHeight);
}

Rect rowRect(const BookOrbitHomeTile& at, const int row) {
  const Rect& tile = at.rect;
  return Rect{tile.x + 4, tile.y + kHeaderHeight + row * kRowHeight, tile.width - 8, kRowHeight};
}

void drawRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const uint8_t* books,
              const char* const* figures, const int count) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const auto& recent = RECENT_BOOKS.getBooks();
  const int rows = std::min(count, rowsIn(at));
  for (int i = 0; i < rows; i++) {
    if (books[i] >= recent.size()) continue;
    const Rect row = rowRect(at, i);
    const int y = row.y + (row.height - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
    const int right = at.rect.x + at.rect.width - kPad;
    int figureWidth = 0;
    if (figures != nullptr && figures[i] != nullptr) {
      figureWidth = renderer.getTextWidth(UI_10_FONT_ID, figures[i]) + 10;
      tiles.drawRightAligned(UI_10_FONT_ID, right, y, figures[i]);
    }
    if (i > 0) renderer.drawLine(at.rect.x + kPad, row.y, right - 1, row.y);
    tiles.drawFitted(UI_10_FONT_ID, at.rect.x + kPad, y, BookOrbitHomeText::bookTitle(recent[books[i]]),
                     right - at.rect.x - kPad - figureWidth, i == 0);
  }
}

void addRowStops(const BookOrbitHomeTile& at, const uint8_t* books, const int count, BookOrbitHomeStops& stops) {
  const int rows = std::min(count, rowsIn(at));
  for (int i = 0; i < rows; i++) stops.add(rowRect(at, i), 6, 0, Action::OpenRecentBook, books[i]);
}

}  // namespace BookOrbitHomeBookRows
