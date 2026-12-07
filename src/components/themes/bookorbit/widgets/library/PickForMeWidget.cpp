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
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeCardBooks& books = context.model.cardBooks;
  const char* empty = !books.indexed ? tr(STR_HOME_OPEN_LIBRARY) : tr(STR_HOME_NO_UNREAD);
  if (at.size() == Size::S1x1) {
    return tiles.drawCell(tile, &icon_home_shuffle_24, nullptr, nullptr,
                          books.hasPick ? books.pick.title.c_str() : tr(STR_HOME_PICK_FOR_ME));
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_PICK_FOR_ME), &icon_home_shuffle_24);
  const int width = tile.width - 2 * kPad;
  if (!books.hasPick) return tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 44, empty, width);
  if (at.rows < 2) {
    tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + 37, books.pick.title.c_str(), width, true);
    return;
  }
  // A tall tile: the cover, and the title beside it over up to four lines.
  constexpr int kCoverTop = 40;
  constexpr int kFooterRoom = 32;
  // Clear of the footer, and at most two fifths of the tile so the title keeps room beside it.
  const int coverWidth = std::min(BookOrbitHomeCardBookCovers::coverWidth(tile.height - kCoverTop - kFooterRoom),
                                  (tile.width - 2 * kPad) * 2 / 5);
  const int coverHeight = coverWidth * 3 / 2;
  BookOrbitHomeCardBookCovers::draw(context, books.pick,
                                    Rect{tile.x + kPad, tile.y + kCoverTop, coverWidth, coverHeight});
  const int textX = tile.x + kPad + coverWidth + 10;
  const int textWidth = tile.x + tile.width - kPad - textX;
  // A tile two cells wide takes the title a size smaller.
  const int font = at.columns >= 4 ? UI_12_FONT_ID : UI_10_FONT_ID;
  int y = tile.y + kCoverTop;
  const int lineHeight = renderer.getLineHeight(font);
  for (const std::string& line :
       renderer.wrappedText(font, books.pick.title.c_str(), textWidth, 4, EpdFontFamily::BOLD)) {
    renderer.drawText(font, textX, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += lineHeight;
  }
  tiles.drawTileFooter(tile, tr(STR_HOME_NEW_TOMORROW));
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
