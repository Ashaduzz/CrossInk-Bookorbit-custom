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
  GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel::CurrentBook& book = context.model.book;
  char count[8];
  snprintf(count, sizeof(count), "%u", static_cast<unsigned>(book.dogEars));
  const Size size = at.size();
  if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_bookmark_24, count, nullptr, tr(STR_HOME_DOG_EARS));
  const int width = tile.width - 2 * kPad;
  const char* chapter = book.dogEarChapter[0] != '\0' ? book.dogEarChapter : "-";
  if (at.rows < 2) {
    // A band: the count in the header, the newest dog-ear's chapter, and the words its page
    // starts with.
    char title[40];
    snprintf(title, sizeof(title), "%s (%s)", tr(STR_HOME_DOG_EARS), count);
    tiles.drawTileHeader(tile, title, &icon_home_bookmark_24);
    if (book.dogEars == 0) return tiles.drawTileFooter(tile, tr(STR_HOME_NO_DOG_EARS));
    tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, tile.y + 37, chapter, width, true);
    if (book.dogEarSnippet[0] != '\0') tiles.drawTileFooter(tile, book.dogEarSnippet);
    return;
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_DOG_EARS), &icon_home_bookmark_24);
  if (book.dogEars == 0) {
    tiles.drawBigValue(tile, count, nullptr, 34);
    return tiles.drawTileFooter(tile, tr(STR_HOME_NO_DOG_EARS));
  }
  tiles.drawBigValue(tile, count, tr(STR_HOME_PAGES), 34);
  tiles.drawFitted(UI_10_FONT_ID, tile.x + kPad, tile.y + 92, chapter, width, true);
  if (book.dogEarSnippet[0] == '\0') return;
  int y = tile.y + 118;
  const int lineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const int lines = (tile.y + tile.height - kPad - y) / lineHeight;
  for (const std::string& line : renderer.wrappedText(SMALL_FONT_ID, book.dogEarSnippet, width, lines)) {
    renderer.drawText(SMALL_FONT_ID, tile.x + kPad, y, line.c_str());
    y += lineHeight;
  }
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
