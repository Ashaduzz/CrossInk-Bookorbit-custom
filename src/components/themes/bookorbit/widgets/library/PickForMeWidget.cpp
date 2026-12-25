// Pick for me: a book on the card that was never opened, a different one each day.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>

#include "CardBookCovers.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

class PickForMeWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void PickForMeWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeCardBooks& books = context.model.cardBooks;
  if (at.size() == Size::S1x1) {
    if (!books.hasPick) return tiles.drawCell(tile, &icon_home_shuffle_24, nullptr, tr(STR_HOME_PICK_FOR_ME));
    // The whole title over three small lines says more than its first word.
    tiles.drawCell(tile, &icon_home_shuffle_24, nullptr, nullptr);
    tiles.drawWrapped(SMALL_FONT_ID, Rect{tile.x + kPad, tile.y + 36, tile.width - 2 * kPad, tile.height - 40},
                      books.pick.title.c_str(), 3);
    return;
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_PICK_FOR_ME), &icon_home_shuffle_24);
  if (!books.hasPick) {
    return tiles.drawNote(body, books.indexed ? tr(STR_HOME_NO_UNREAD) : tr(STR_HOME_OPEN_LIBRARY));
  }
  if (at.rows < 2) {
    tiles.drawBookTitle(BOOK_12_FONT_ID, body, books.pick.title.c_str(), 2);
    return;
  }
  // A tall tile: the cover, and the title beside it over up to five lines.
  constexpr int kCoverTop = 40;
  constexpr int kFooterRoom = 32;
  // Clear of the footer, and at most two fifths of the tile so the title keeps room beside it.
  const int coverWidth =
      std::min(BookOrbitHomeCardBookCovers::coverWidth(tile.height - kCoverTop - kFooterRoom), body.width * 2 / 5);
  const int coverHeight = coverWidth * 3 / 2;
  BookOrbitHomeCardBookCovers::draw(context, books.pick, Rect{body.x, tile.y + kCoverTop, coverWidth, coverHeight});
  const int textX = body.x + coverWidth + 12;
  // A tile two cells wide takes the title smaller.
  tiles.drawBookTitle(at.columns >= 4 ? BOOK_14_FONT_ID : BOOK_10_FONT_ID,
                      Rect{textX, tile.y + kCoverTop - 4, body.x + body.width - textX, coverHeight},
                      books.pick.title.c_str(), 5);
  tiles.drawCaption(body, tr(STR_HOME_NEW_TOMORROW));
}

void PickForMeWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  if (context.model.cardBooks.hasPick) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenCardBook, 0);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::pickForMe() {
  static constexpr PickForMeWidget kWidget;
  return kWidget;
}
