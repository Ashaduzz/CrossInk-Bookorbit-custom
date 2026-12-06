#pragma once

#include "components/themes/bookorbit/BookOrbitHomeCardBooks.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"

// The covers of books on the card that Home has no recent entry for (Pick for me, To-read
// pile): the thumbnail the reader made when it prepared or opened the book, otherwise a
// plain book.
namespace BookOrbitHomeCardBookCovers {

// The cover width for a height, at the 2:3 of a book.
inline int coverWidth(const int height) { return height * 2 / 3; }

void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeCardBooks::Book& book, const Rect& slot);

}  // namespace BookOrbitHomeCardBookCovers
