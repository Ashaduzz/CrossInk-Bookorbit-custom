// Words looked up: the latest words the dictionary found for in the current book.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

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

class WordsLookedUpWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void WordsLookedUpWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel::CurrentBook& book = context.model.book;
  const Size size = at.size();
  if (size == Size::S1x1) {
    // A word is wider than a number: the newest one, fitted to the cell.
    tiles.drawCell(tile, &icon_home_words_24, book.wordCount > 0 ? nullptr : "-", nullptr,
                   tr(STR_HOME_WORDS_LOOKED_UP));
    if (book.wordCount > 0) {
      tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + BookOrbitHomeTiles::kCellValueTop + 8, book.words[0],
                       tile.width - 2 * kPad, true);
    }
    return;
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_WORDS_LOOKED_UP), &icon_home_words_24);
  if (book.wordCount == 0) {
    tiles.drawTileFooter(tile, tr(STR_HOME_NO_WORDS));
    return;
  }
  if (at.rows < 2) {
    // A band: the newest word in bold, the ones before it under it.
    char rest[96] = "";
    for (int i = 1; i < book.wordCount; i++) {
      if (i > 1) strncat(rest, ", ", sizeof(rest) - strlen(rest) - 1);
      strncat(rest, book.words[i], sizeof(rest) - strlen(rest) - 1);
    }
    tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + 37, book.words[0], tile.width - 2 * kPad, true);
    if (rest[0] != '\0') tiles.drawTileFooter(tile, rest);
    return;
  }
  // A tall tile: one word a line, in two columns when the tile is wide.
  const int columns = at.columns >= 4 ? 2 : 1;
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID) + 4;
  const int top = tile.y + 40;
  const int rows = std::max(1, (tile.y + tile.height - kPad - top) / lineHeight);
  const int columnWidth = (tile.width - 2 * kPad) / columns;
  for (int i = 0; i < book.wordCount && i < rows * columns; i++) {
    const int x = tile.x + kPad + (i / rows) * columnWidth;
    const int y = top + (i % rows) * lineHeight;
    tiles.drawFitted(UI_12_FONT_ID, x, y, book.words[i], columnWidth - kPad, i == 0);
  }
}

void WordsLookedUpWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                   BookOrbitHomeStops& stops) const {
  const BookOrbitHomeModel& model = context.model;
  if (!model.hasCurrentBook()) return;
  stops.add(at.rect, kTileRadius, kRingOutset, model.book.wordCount > 0 ? Action::OpenWordsLookedUp : Action::OpenBook);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::wordsLookedUp() {
  static constexpr WordsLookedUpWidget kWidget;
  return kWidget;
}
