// To-read pile: how many books on the card were never opened, with the newest ones' covers.
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "CardBookCovers.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using CardBooks = BookOrbitHomeCardBooks;
using BookOrbitHomeLayout::kPad;
using FigureSize = BookType::FigureSize;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

constexpr int kCoverTop = 80;  // under the count
constexpr int kCoverGap = 8;

// The covers' slots in a tall tile, as many as fit: drawn and walked the same.
int coverSlots(const BookOrbitHomeTile& at, const CardBooks& books, Rect* slots) {
  const Rect& tile = at.rect;
  const int height = tile.height - kCoverTop - kPad;
  const int width = BookOrbitHomeCardBookCovers::coverWidth(height);
  if (height <= 0 || width <= 0) return 0;
  const int fit = (tile.width - 2 * kPad + kCoverGap) / (width + kCoverGap);
  const int count = std::min<int>(fit, books.pileCount);
  for (int i = 0; i < count; i++) {
    slots[i] = Rect{tile.x + kPad + i * (width + kCoverGap), tile.y + kCoverTop, width, height};
  }
  return count;
}

class ToReadPileWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void ToReadPileWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const CardBooks& books = context.model.cardBooks;
  char count[24];
  if (at.size() == Size::S1x1) {
    snprintf(count, sizeof(count), "%u", static_cast<unsigned>(books.unstarted));
    return tiles.drawCell(tile, &icon_home_books_24, books.indexed ? count : nullptr, tr(STR_HOME_UNREAD));
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_TO_READ), &icon_home_books_24);
  if (!books.indexed) return tiles.drawNote(body, tr(STR_HOME_OPEN_LIBRARY));
  snprintf(count, sizeof(count), "%u %s", static_cast<unsigned>(books.unstarted), tr(STR_HOME_BOOKS));
  if (at.rows < 2) {
    tiles.drawFigure(body, count, tr(STR_HOME_UNOPENED), FigureSize::Large);
    return;
  }
  tiles.drawFigure(Rect{body.x, body.y, body.width, tile.y + kCoverTop - 10 - body.y}, count, nullptr,
                   FigureSize::Large);
  Rect slots[CardBooks::kPile];
  const int shown = coverSlots(at, books, slots);
  for (int i = 0; i < shown; i++) BookOrbitHomeCardBookCovers::draw(context, books.pile[i], slots[i]);
}

void ToReadPileWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                BookOrbitHomeStops& stops) const {
  const CardBooks& books = context.model.cardBooks;
  Rect slots[CardBooks::kPile];
  const int shown = at.rows >= 2 && at.size() != Size::S1x1 ? coverSlots(at, books, slots) : 0;
  if (shown == 0) {
    // The Library's newest books first is where the pile sits.
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenLibrary);
    return;
  }
  for (int i = 0; i < shown; i++) stops.add(slots[i], 4, kRingOutset, Action::OpenCardBook, CardBooks::kPileArg + i);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::toReadPile() {
  static constexpr ToReadPileWidget kWidget;
  return kWidget;
}
