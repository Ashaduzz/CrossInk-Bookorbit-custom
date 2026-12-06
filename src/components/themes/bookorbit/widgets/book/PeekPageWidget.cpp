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
  const char* hint = pinned ? tr(STR_HOME_SELECT_TO_OPEN) : tr(STR_HOME_NO_PEEK_PAGE);
  if (at.size() == Size::S1x1) {
    return tiles.drawCell(tile, &icon_home_pin_24, pinned ? tr(STR_HOME_PINNED) : "-", nullptr, tr(STR_HOME_PEEK_PAGE));
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_PEEK_PAGE), &icon_home_pin_24);
  tiles.drawTileFooter(tile, hint);
  if (!model.hasCurrentBook()) return;
  const char* title = BookOrbitHomeText::bookTitle(model.data.books->front());
  const int width = tile.width - 2 * kPad;
  if (at.rows < 2) {
    tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + 37, title, width, true);
    return;
  }
  // A tall tile: the title over as many lines as it takes, up to three.
  int y = tile.y + 44;
  const int lineHeight = context.renderer.getLineHeight(UI_12_FONT_ID);
  for (const std::string& line : context.renderer.wrappedText(UI_12_FONT_ID, title, width, 3, EpdFontFamily::BOLD)) {
    context.renderer.drawText(UI_12_FONT_ID, tile.x + kPad, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += lineHeight;
  }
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
