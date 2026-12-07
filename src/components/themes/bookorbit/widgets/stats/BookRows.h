#pragma once

#include <cstdint>

#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"

// The lists of books (Finished this year, Most read, Gathering dust, Series progress): a
// title a row with a figure at its right, each row a stop that opens its book.
namespace BookOrbitHomeBookRows {

constexpr int kRowHeight = 34;

// How many rows fit under the tile's header.
int rowsIn(const BookOrbitHomeTile& at);
// The row's rect inside the tile.
Rect rowRect(const BookOrbitHomeTile& at, int row);
// Rows for the recent books at those indices, each with its figure; null figures are left out.
void drawRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const uint8_t* books,
              const char* const* figures, int count);
void addRowStops(const BookOrbitHomeTile& at, const uint8_t* books, int count, BookOrbitHomeStops& stops);

// The same rows for any books, by title: bold marks those that are set in bold (null: the
// first one only).
void drawTitleRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const char* const* titles,
                   const char* const* figures, int count, const bool* bold = nullptr);
// A stop a row, each the action with args from firstArg up.
void addActionRows(const BookOrbitHomeTile& at, BookOrbitHomeStops::Action action, int firstArg, int count,
                   BookOrbitHomeStops& stops);

}  // namespace BookOrbitHomeBookRows
