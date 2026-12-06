#include "CardBookCovers.h"

#include "RecentBooksStore.h"

namespace BookOrbitHomeCardBookCovers {

void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeCardBooks::Book& book, const Rect& slot) {
  RecentBook asRecent;
  asRecent.path = book.path;
  asRecent.title = book.title;
  // Any cover path makes the tiles look for the EPUB's thumbnail at this size.
  asRecent.coverBmpPath = "thumb";
  context.tiles.drawCover(asRecent, slot, false);
}

}  // namespace BookOrbitHomeCardBookCovers
