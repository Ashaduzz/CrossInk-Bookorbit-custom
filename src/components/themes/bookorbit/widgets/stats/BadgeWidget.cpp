// The server's next badge and how far along it is.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;

class BadgeWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void BadgeWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Size size = at.size();
  const bool hasBadge = context.model.snapshot && context.model.snapshot->badgeThreshold > 0;
  if (!hasBadge) {
    if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_award_24, nullptr, tr(STR_HOME_NEXT_BADGE));
    return tiles.drawNote(tiles.drawTile(tile, tr(STR_HOME_NEXT_BADGE), &icon_home_award_24), tr(STR_HOME_NOTHING_YET));
  }
  const BookOrbitHomeSnapshot& snapshot = *context.model.snapshot;
  const float progress = static_cast<float>(snapshot.badgeProgress) / static_cast<float>(snapshot.badgeThreshold);
  char percent[8];
  snprintf(percent, sizeof(percent), "%d%%", static_cast<int>(std::min(1.0f, progress) * 100.0f));
  if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_award_24, percent, snapshot.badgeName);

  char counts[24];
  snprintf(counts, sizeof(counts), tr(STR_HOME_BADGE_PROGRESS_FORMAT), static_cast<unsigned>(snapshot.badgeProgress),
           static_cast<unsigned>(snapshot.badgeThreshold));
  constexpr int kBarHeight = 10;
  if (at.rows < 2) {
    // The badge's name over its bar, with the share at the bar's end.
    const Rect body = tiles.drawTile(tile, tr(STR_HOME_NEXT_BADGE), &icon_home_award_24);
    const int barY = body.y + body.height - kBarHeight - 6;
    tiles.drawBookTitle(BOOK_10_FONT_ID, Rect{body.x, body.y, body.width, barY - body.y}, snapshot.badgeName, 1);
    const BookType::Figure share =
        BookType::fitFigure(context.renderer, percent, body.width / 3, BookType::FigureSize::Small);
    tiles.drawProgressBar(body.x, barY, body.width - share.width - 10, kBarHeight, progress);
    tiles.drawFigure(Rect{body.x + body.width - share.width, barY - 12, share.width, kBarHeight + 18}, percent, nullptr,
                     BookType::FigureSize::Small);
    return;
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_NEXT_BADGE), &icon_home_award_24);
  tiles.drawBookTitle(size == Size::S4x2 ? BOOK_14_FONT_ID : BOOK_12_FONT_ID, body, snapshot.badgeName, 2);
  const int barY = body.y + body.height - 22 - 8 - kBarHeight;
  tiles.drawFigure(Rect{body.x, body.y, body.width, barY - 8 - body.y}, percent, nullptr, BookType::FigureSize::Huge);
  tiles.drawProgressBar(body.x, barY, body.width, kBarHeight, progress);
  tiles.drawCaption(body, counts);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::badge() {
  static constexpr BadgeWidget kWidget;
  return kWidget;
}
