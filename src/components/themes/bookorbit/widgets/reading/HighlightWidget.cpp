// The server's highlight of the day, and the book it comes from.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "components/UiAppHelpers.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

bool hasHighlight(const BookOrbitHomeModel& model) {
  return model.snapshot && model.snapshot->highlightText[0] != '\0';
}

class HighlightWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void HighlightWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const bool shown = hasHighlight(context.model);
  if (at.size() == Size::S1x1) {
    tiles.drawCell(tile, &icon_home_quote_24, nullptr, shown ? nullptr : tr(STR_HOME_HIGHLIGHT));
    if (!shown) return;
    tiles.drawWrapped(SMALL_FONT_ID, Rect{tile.x + kPad, tile.y + 36, tile.width - 2 * kPad, tile.height - 40},
                      context.model.snapshot->highlightText, 3);
    return;
  }
  if (!shown) {
    return tiles.drawNote(tiles.drawTile(tile, tr(STR_HOME_HIGHLIGHT), &icon_home_quote_24), tr(STR_HOME_NOTHING_YET));
  }
  const BookOrbitHomeSnapshot& snapshot = *context.model.snapshot;
  const char* quote = snapshot.highlightText;
  const bool hasBook = snapshot.highlightBook[0] != '\0';
  if (at.rows < 2) {
    // The quote mark says what it is, which leaves the name's line to the book.
    const Rect body =
        tiles.drawTile(tile, hasBook ? snapshot.highlightBook : tr(STR_HOME_HIGHLIGHT), &icon_home_quote_24);
    const int font = at.columns >= 4 ? BookType::titleFont(renderer, BOOK_12_FONT_ID, quote) : SMALL_FONT_ID;
    tiles.drawWrapped(font, Rect{body.x, body.y, body.width, body.height + 4}, quote, 3);
    return;
  }
  // The quote in the book face, halfway between the name and the book it is from.
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_HIGHLIGHT), &icon_home_quote_24);
  if (hasBook) tiles.drawCaption(body, snapshot.highlightBook);
  const int font = BookType::titleFont(renderer, BOOK_12_FONT_ID, quote);
  const int lineHeight = renderer.getLineHeight(font);
  const int height = body.height - (hasBook ? 26 : 0);
  const int lines = static_cast<int>(renderer.wrappedText(font, quote, body.width, height / lineHeight).size());
  const int spare = std::max(0, height - lines * lineHeight) / 2;
  tiles.drawWrapped(font, Rect{body.x, body.y + spare, body.width, height - spare}, quote, 6);
}

void HighlightWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  if (hasHighlight(context.model)) stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenSavedItems);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::highlight() {
  static constexpr HighlightWidget kWidget;
  return kWidget;
}
