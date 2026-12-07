// Words looked up: the newest words in My Words, of any book, and the start of the newest
// one's definition.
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
  const BookOrbitHomeModel::WordsSummary& words = context.model.savedWords;
  const Size size = at.size();
  if (size == Size::S1x1) {
    // A word is wider than a number: the newest one, fitted to the cell.
    tiles.drawCell(tile, &icon_home_words_24, words.count > 0 ? nullptr : "-", nullptr, tr(STR_HOME_WORDS_LOOKED_UP));
    if (words.count > 0) {
      tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + BookOrbitHomeTiles::kCellValueTop + 8, words.words[0],
                       tile.width - 2 * kPad, true);
    }
    return;
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_WORDS_LOOKED_UP), &icon_home_words_24);
  if (words.count == 0) {
    tiles.drawTileFooter(tile, tr(STR_HOME_NO_WORDS));
    return;
  }
  const int width = tile.width - 2 * kPad;
  if (at.rows < 2) {
    // A band: the newest word in bold, the start of its definition under it.
    tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + 37, words.words[0], width, true);
    if (words.definition[0] != '\0') tiles.drawTileFooter(tile, words.definition);
    return;
  }
  // A tall tile: the newest word and the start of its definition, then the words before it,
  // one a line, in two columns when the tile is wide.
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID) + 4;
  const int smallLine = renderer.getLineHeight(UI_10_FONT_ID);
  const int bottom = tile.y + tile.height - kPad;
  int y = tile.y + 40;
  tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, y, words.words[0], width, true);
  y += lineHeight;
  if (words.definition[0] != '\0') {
    // Leave a line for the older words when there are any.
    const int room = (bottom - y - (words.count > 1 ? lineHeight : 0)) / smallLine;
    for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, words.definition, width, std::min(3, room))) {
      renderer.drawText(UI_10_FONT_ID, tile.x + kPad, y, line.c_str());
      y += smallLine;
    }
    y += 4;
  }
  const int columns = at.columns >= 4 ? 2 : 1;
  const int rows = std::max(0, (bottom - y) / lineHeight);
  const int columnWidth = width / columns;
  for (int i = 1; i < words.count && i - 1 < rows * columns; i++) {
    const int x = tile.x + kPad + ((i - 1) / rows) * columnWidth;
    tiles.drawFitted(UI_12_FONT_ID, x, y + ((i - 1) % rows) * lineHeight, words.words[i], columnWidth - kPad);
  }
}

void WordsLookedUpWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                                   BookOrbitHomeStops& stops) const {
  // My Words, of every book: it explains itself when nothing is saved yet.
  stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenWordsLookedUp);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::wordsLookedUp() {
  static constexpr WordsLookedUpWidget kWidget;
  return kWidget;
}
