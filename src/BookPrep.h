#pragma once

class Epub;
class GfxRenderer;

// Getting books ready before they are opened or shown (this fork's speed work):
// the BookOrbit Home's cover thumbs, and for new downloads their book.bin and CSS,
// so neither the reader nor Home stops on a "Loading" popup for them.
namespace BookPrep {

// The sizes the BookOrbit Home's pages draw a recent book's cover at: the current book's
// tiles and the rows of the other books, from the pages as they are saved. Home is always
// portrait, so they are worked out in portrait whatever the caller's orientation. Call
// with the render lock held (or before the render task runs): the orientation changes
// for the duration. Empty when the plan cannot be allocated.
struct HomeCoverSizes {
  // Three for the current book and one for the rows (BookOrbitHomeStore::CoverPlan).
  static constexpr int MAX = 4;
  int count = 0;
  int width[MAX] = {};
  int height[MAX] = {};
};
HomeCoverSizes homeCoverSize(GfxRenderer& renderer);

// True when every one of the book's Home thumbs is on the card.
bool hasHomeCovers(const Epub& epub, const HomeCoverSizes& sizes);
// Makes the Home thumbs the book lacks; the EPUB must be loaded. False when one could
// not be made.
bool makeHomeCovers(const Epub& epub, GfxRenderer& renderer, const HomeCoverSizes& sizes);

// The sleep sync, after Download Missing Books: the five newest downloads get their
// book.bin, CSS and Home thumbs. stop() is polled between books.
void prepareNewBooks(GfxRenderer& renderer, bool (*stop)());

}  // namespace BookPrep
