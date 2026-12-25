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
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel::WordsSummary& words = context.model.savedWords;
  const Size size = at.size();
  if (size == Size::S1x1) {
    // A word is wider than a number: the newest one, fitted to the cell.
    tiles.drawCell(tile, &icon_home_words_24, nullptr, tr(STR_HOME_WORDS_LOOKED_UP));
    if (words.count > 0) {
      const char* word = words.words[0];
      const int width = tile.width - 2 * kPad;
      const int font = BookType::titleFont(context.renderer, BOOK_10_FONT_ID, word);
      const bool fits = context.renderer.getTextWidth(font, word, EpdFontFamily::BOLD) <= width;
      tiles.drawFitted(fits ? font : SMALL_FONT_ID, tile.x + kPad, tile.y + 46, word, width, true);
    }
    return;
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_WORDS_LOOKED_UP), &icon_home_words_24);
  if (words.count == 0) return tiles.drawNote(body, tr(STR_HOME_NO_WORDS));
  const bool defined = words.definition[0] != '\0';
  if (at.rows < 2) {
    // A band: the newest word, the start of its definition under it.
    tiles.drawBookTitle(BOOK_14_FONT_ID, body, words.words[0], 1);
    if (defined) tiles.drawCaption(body, words.definition);
    return;
  }
  // A tall tile: the newest word and the start of its definition, then the words before it,
  // one a line, in two columns when the tile is wide.
  constexpr int kWordHeight = 28;
  const int columns = at.columns >= 4 ? 2 : 1;
  const int older = words.count - 1;
  int y = tiles.drawBookTitle(BOOK_14_FONT_ID, body, words.words[0], 1) + 2;
  if (defined) {
    // Leave two lines for the older words when there are as many.
    const int kept = std::min(2, (older + columns - 1) / columns) * kWordHeight + (older > 0 ? 8 : 0);
    const int font =
        columns > 1 ? BookType::titleFont(context.renderer, BOOK_12_FONT_ID, words.definition) : SMALL_FONT_ID;
    y = tiles.drawWrapped(font, Rect{body.x, y, body.width, body.y + body.height - kept - y}, words.definition, 3);
  }
  const int bottom = body.y + body.height;
  const int rows = std::max(0, std::min((older + columns - 1) / columns, (bottom - y - 4) / kWordHeight));
  if (rows == 0) return;
  const int columnWidth = (body.width - (columns - 1) * 20) / columns;
  const int top = bottom - rows * kWordHeight;
  for (int i = 0; i < older && i < rows * columns; i++) {
    const Rect area{body.x + (i / rows) * (columnWidth + 20), top + (i % rows) * kWordHeight, columnWidth, kWordHeight};
    tiles.drawBookTitle(BOOK_10_FONT_ID, area, words.words[i + 1], 1);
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
