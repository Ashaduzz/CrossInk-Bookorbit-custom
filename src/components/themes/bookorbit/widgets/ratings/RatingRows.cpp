#include "RatingRows.h"

#include <GfxRenderer.h>

#include <algorithm>

#include "components/RatingStarsIcon.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/widgets/stats/BookRows.h"
#include "fontIds.h"

namespace BookOrbitHomeRatingRows {
namespace {
using BookOrbitHomeLayout::kPad;
}  // namespace

int drawStars(const GfxRenderer& renderer, const int x, const int y, const uint8_t quarters) {
  const freeink::ui::BitmapRef* stars = RatingStarsIcon::forQuarters(quarters);
  if (stars == nullptr) return 0;
  freeink::ui::GfxRendererTarget target(renderer);
  target.bitmap(freeink::ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(stars->width),
                                  static_cast<int16_t>(stars->height)},
                *stars, freeink::ui::BitmapMode::Center);
  return stars->width;
}

void drawRows(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const Book* books,
              const int count) {
  const GfxRenderer& renderer = context.renderer;
  const int rows = std::min(count, BookOrbitHomeBookRows::rowsIn(at));
  const int right = at.rect.x + at.rect.width - kPad;
  const freeink::ui::BitmapRef* sample = RatingStarsIcon::forQuarters(0);
  const int starsWidth = sample != nullptr ? sample->width : 0;
  for (int i = 0; i < rows; i++) {
    const Rect row = BookOrbitHomeBookRows::rowRect(at, i);
    const int y = row.y + (row.height - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
    if (i > 0) renderer.drawLine(at.rect.x + kPad, row.y, right - 1, row.y);
    // The stars only where the title keeps room beside them.
    const bool stars = starsWidth > 0 && at.rect.width - 2 * kPad - starsWidth >= 120;
    int titleWidth = right - at.rect.x - kPad;
    if (stars) {
      drawStars(renderer, right - starsWidth, row.y + (row.height - sample->height) / 2, books[i].quarters);
      titleWidth -= starsWidth + 10;
    }
    context.tiles.drawFitted(UI_10_FONT_ID, at.rect.x + kPad, y, books[i].title.c_str(), titleWidth, i == 0);
  }
}

void addRowStops(const BookOrbitHomeTile& at, const int count, const BookOrbitHomeStops::Action action,
                 BookOrbitHomeStops& stops) {
  const int rows = std::min(count, BookOrbitHomeBookRows::rowsIn(at));
  for (int i = 0; i < rows; i++) stops.add(BookOrbitHomeBookRows::rowRect(at, i), 6, 0, action, i);
}

}  // namespace BookOrbitHomeRatingRows
