// Dog-ears: how many pages of the current book are bookmarked, and the newest of them.
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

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

class DogEarsWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void DogEarsWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel::CurrentBook& book = context.model.book;
  char count[8];
  snprintf(count, sizeof(count), "%u", static_cast<unsigned>(book.dogEars));
  if (at.size() == Size::S1x1) return tiles.drawCell(tile, &icon_home_bookmark_24, count, tr(STR_HOME_DOG_EARS));
  if (book.dogEars == 0) {
    return tiles.drawNote(tiles.drawTile(tile, tr(STR_HOME_DOG_EARS), &icon_home_bookmark_24),
                          tr(STR_HOME_NO_DOG_EARS));
  }
  // The newest dog-ear's chapter, and the words its page starts with.
  const Rect body = tiles.drawTileWith(tile, tr(STR_HOME_DOG_EARS), count);
  const bool hasSnippet = book.dogEarSnippet[0] != '\0';
  const bool hasChapter = book.dogEarChapter[0] != '\0';
  if (at.rows < 2) {
    if (hasChapter) tiles.drawBookTitle(BOOK_12_FONT_ID, body, book.dogEarChapter, hasSnippet ? 1 : 2);
    if (hasSnippet) tiles.drawCaption(body, book.dogEarSnippet);
    return;
  }
  int y = body.y;
  if (hasChapter) y = tiles.drawBookTitle(BOOK_12_FONT_ID, body, book.dogEarChapter, 2) + 8;
  if (!hasSnippet) return;
  constexpr int kMaxLines = 6;
  tiles.drawWrapped(BookType::titleFont(context.renderer, BOOK_12_FONT_ID, book.dogEarSnippet),
                    Rect{body.x, y, body.width, body.y + body.height + 4 - y}, book.dogEarSnippet, kMaxLines);
}

void DogEarsWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                             BookOrbitHomeStops& stops) const {
  const BookOrbitHomeModel& model = context.model;
  if (!model.hasCurrentBook()) return;
  stops.add(at.rect, kTileRadius, kRingOutset, model.book.dogEars > 0 ? Action::OpenDogEars : Action::OpenBook);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::dogEars() {
  static constexpr DogEarsWidget kWidget;
  return kWidget;
}
