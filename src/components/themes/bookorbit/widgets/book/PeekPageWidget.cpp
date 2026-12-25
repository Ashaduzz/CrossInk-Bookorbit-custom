// Peek page: whether the current book has a pinned page, and a way straight to it.
#include <GfxRenderer.h>
#include <I18n.h>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

class PeekPageWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void PeekPageWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const bool pinned = model.book.peekPinned;
  if (at.size() == Size::S1x1) {
    return tiles.drawCell(tile, &icon_home_pin_24, pinned ? tr(STR_HOME_PINNED) : nullptr, tr(STR_HOME_PEEK_PAGE));
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_PEEK_PAGE), &icon_home_pin_24);
  if (!pinned || !model.hasCurrentBook()) return tiles.drawNote(body, tr(STR_HOME_NO_PEEK_PAGE));
  tiles.drawCaption(body, tr(STR_HOME_SELECT_TO_OPEN));
  constexpr int kCaptionRoom = 24;
  const bool tall = at.rows >= 2;
  tiles.drawBookTitle(tall && at.columns >= 4 ? BOOK_14_FONT_ID : BOOK_12_FONT_ID,
                      Rect{body.x, body.y, body.width, body.height - kCaptionRoom},
                      BookOrbitHomeText::bookTitle(model.data.books->front()), tall ? 4 : 1);
}

void PeekPageWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                              BookOrbitHomeStops& stops) const {
  const BookOrbitHomeModel& model = context.model;
  if (!model.hasCurrentBook()) return;
  stops.add(at.rect, kTileRadius, kRingOutset, model.book.peekPinned ? Action::OpenPeekPage : Action::OpenBook);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::peekPage() {
  static constexpr PeekPageWidget kWidget;
  return kWidget;
}
