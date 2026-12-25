#pragma once

#include <cstdint>

#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"

// The lists of books (Finished this year, Most read, Gathering dust, Series progress): a
// title a row with a dotted leader to its figure, each row a stop that opens its book.
namespace BookOrbitHomeBookRows {

// How many rows fit under the tile's header. A tall tile two cells wide has fewer, each with
// room for a title over two lines: three whole titles say more than five cut short.
int rowsIn(const BookOrbitHomeTile& at);
// The rect of one of count rows inside the tile; a few of them share out its height.
Rect rowRect(const BookOrbitHomeTile& at, int row, int count);
// Rows for the recent books at those indices, each with its figure; null figures are left out.
void drawRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const uint8_t* books,
              const char* const* figures, int count);
void addRowStops(const BookOrbitHomeTile& at, const uint8_t* books, int count, BookOrbitHomeStops& stops);

// The same rows for any books, by title.
void drawTitleRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const char* const* titles,
                   const char* const* figures, int count);
// A stop a row, each the action with args from firstArg up.
void addActionRows(const BookOrbitHomeTile& at, BookOrbitHomeStops::Action action, int firstArg, int count,
                   BookOrbitHomeStops& stops);

}  // namespace BookOrbitHomeBookRows
