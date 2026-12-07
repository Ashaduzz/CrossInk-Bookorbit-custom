#pragma once

#include <cstdint>

#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"

// The ratings tiles' lists (Rate these, Your favourites): a title a row with its stars at
// the right, each row a stop.
namespace BookOrbitHomeRatingRows {

using Book = BookOrbitHomeModel::Ratings::Book;

// A row of five stars filled to the rating (quarter stars, 0: five empty ones), its top left
// at x, y. Returns its width, 0 in a build without ratings.
int drawStars(const GfxRenderer& renderer, int x, int y, uint8_t quarters);
void drawRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const Book* books, int count);
void addRowStops(const BookOrbitHomeTile& at, int count, BookOrbitHomeStops::Action action, BookOrbitHomeStops& stops);

}  // namespace BookOrbitHomeRatingRows
