// What the card holds: the Library's books, the catalog's downloads, and the space used.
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
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using FigureSize = BookType::FigureSize;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

// Decimal gigabytes, as card capacities are sold: one decimal under 10 GB.
void formatGigabytes(const uint64_t bytes, char* out, const size_t outSize) {
  const auto tenths = static_cast<unsigned long>((bytes + 50000000ull) / 100000000ull);
  if (tenths >= 100) {
    snprintf(out, outSize, "%lu", (tenths + 5) / 10);
  } else {
    snprintf(out, outSize, "%lu.%lu", tenths / 10, tenths % 10);
  }
}

class CardWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

// The Library's books and the ones the catalog downloaded, with a bar of how full the card
// is over its used and total space.
void CardWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  char count[24] = "";
  if (model.cardBookCount >= 0) snprintf(count, sizeof(count), "%ld", static_cast<long>(model.cardBookCount));
  const Size size = at.size();
  if (size == Size::S1x1) {
    return tiles.drawCell(tile, &icon_home_card_24, count[0] != '\0' ? count : nullptr, tr(STR_HOME_ON_CARD));
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_ON_CARD), &icon_home_card_24);
  if (count[0] == '\0') return tiles.drawNote(body, tr(STR_HOME_OPEN_LIBRARY));
  char books[32];
  snprintf(books, sizeof(books), "%s %s", count, tr(STR_HOME_BOOKS));

  const bool hasSpace = model.cardTotalBytes > 0;
  char space[24] = "";
  float fraction = 0.0f;
  if (hasSpace) {
    char used[8];
    char total[8];
    formatGigabytes(model.cardUsedBytes, used, sizeof(used));
    formatGigabytes(model.cardTotalBytes, total, sizeof(total));
    snprintf(space, sizeof(space), tr(STR_HOME_STORAGE_FORMAT), used, total);
    fraction = static_cast<float>(static_cast<double>(model.cardUsedBytes) / static_cast<double>(model.cardTotalBytes));
  }
  constexpr int kBarHeight = 10;
  constexpr int kCaptionRoom = 21 + 8;
  if (at.rows < 2) {
    const int end = tiles.drawFigure(body, books, hasSpace ? space : nullptr, FigureSize::Large);
    if (!hasSpace) return;
    const int barX = size == Size::S4x1 ? body.x + body.width / 2 : end + 14;
    const int barWidth = body.x + body.width - barX;
    constexpr int kMinBar = 30;
    if (barWidth >= kMinBar) {
      tiles.drawProgressBar(barX, body.y + body.height - kCaptionRoom - kBarHeight - 4, barWidth, kBarHeight, fraction);
    }
    return;
  }
  const int barY = body.y + body.height - kCaptionRoom - kBarHeight;
  // Without an account nothing came from the catalog.
  constexpr int kRowHeight = 30;
  const int listTop = barY - 8 - (model.hasAccount ? kRowHeight : 0);
  tiles.drawFigure(Rect{body.x, body.y, body.width, listTop - 6 - body.y}, books, nullptr, FigureSize::Giant);
  if (model.hasAccount) {
    char server[12];
    snprintf(server, sizeof(server), "%ld", static_cast<long>(model.serverBookCount));
    const char* name = tr(STR_BOOKORBIT);
    const char* value = server;
    tiles.drawLedger(Rect{body.x, listTop, body.width, kRowHeight}, &name, &value, 1);
  }
  if (!hasSpace) return;
  tiles.drawProgressBar(body.x, barY, body.width, kBarHeight, fraction);
  char percent[8];
  snprintf(percent, sizeof(percent), "%d%%", static_cast<int>(fraction * 100.0f + 0.5f));
  constexpr int kPercentWidth = 44;
  tiles.drawCaption(Rect{body.x, body.y, body.width - kPercentWidth, body.height}, space);
  tiles.drawRightAligned(SMALL_FONT_ID, body.x + body.width, body.y + body.height - 21, percent);
}

void CardWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                          BookOrbitHomeStops& stops) const {
  stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenLibrary);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::card() {
  static constexpr CardWidget kWidget;
  return kWidget;
}
