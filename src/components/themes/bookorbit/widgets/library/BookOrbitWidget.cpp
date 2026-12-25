// The BookOrbit account: when it last synced, and a sync on Confirm. Without an account,
// a way into the Library.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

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
using BookOrbitHomeText::copyInitial;
using BookOrbitHomeText::formatCount;

// How long ago the snapshot was fetched: empty when the clock was not set, or set back.
void formatSyncAge(const BookOrbitHomeSnapshot& snapshot, char* out, const size_t outSize) {
  out[0] = '\0';
  const time_t now = time(nullptr);
  if (snapshot.generatedAt == 0 || now < static_cast<time_t>(snapshot.generatedAt)) return;
  const uint32_t minutes = static_cast<uint32_t>(now - snapshot.generatedAt) / 60u;
  if (minutes < 60) {
    snprintf(out, outSize, "%lu min", static_cast<unsigned long>(minutes));
  } else if (minutes < 48u * 60u) {
    BookOrbitHomeText::formatHours(minutes / 60u, out, outSize);
  } else {
    char dayInitial[5];
    copyInitial(tr(STR_HOME_DAYS), 0, dayInitial, sizeof(dayInitial));
    snprintf(out, outSize, "%lu %s", static_cast<unsigned long>(minutes / (24u * 60u)), dayInitial);
  }
}

class BookOrbitWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void BookOrbitWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const Size size = at.size();
  if (!model.hasAccount) {
    if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_books_24, nullptr, tr(STR_LIBRARY));
    return tiles.drawCaption(tiles.drawTile(tile, tr(STR_LIBRARY), &icon_home_books_24), tr(STR_BROWSE));
  }
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  char age[16] = "";
  if (snapshot) formatSyncAge(*snapshot, age, sizeof(age));
  if (size == Size::S1x1) {
    return tiles.drawCell(tile, &icon_home_refresh_24, age[0] != '\0' ? age : nullptr, tr(STR_BOOKORBIT));
  }
  const bool named = snapshot && snapshot->displayName[0] != '\0';
  const Rect body = tiles.drawTile(tile, tr(STR_BOOKORBIT), &icon_home_refresh_24);
  // Without a sync there is nothing to say but how to make one.
  if (age[0] == '\0') {
    if (!snapshot) tiles.drawNote(Rect{body.x, body.y, body.width, 22}, tr(STR_HOME_NOT_SYNCED));
    return tiles.drawCaption(body, tr(STR_HOME_SYNC_NOW));
  }
  char synced[32];
  snprintf(synced, sizeof(synced), tr(STR_HOME_SYNCED_AGO_FORMAT), age);
  if (at.rows < 2) {
    tiles.drawFigure(body, synced, tr(STR_HOME_SYNC_NOW), FigureSize::Large);
    if (size == Size::S4x1 && named) {
      const int half = body.width / 2;
      const char* name = snapshot->displayName;
      const int width = std::min(half - 14, context.renderer.getTextWidth(SMALL_FONT_ID, name));
      tiles.drawFitted(SMALL_FONT_ID, body.x + body.width - width, body.y + body.height - 21, name, width);
    }
    return;
  }
  constexpr int kListHeight = 64;
  const char* names[2] = {};
  char numbers[2][12];
  const char* values[2] = {numbers[0], numbers[1]};
  int count = 0;
  const auto addRow = [&](const char* name, const int32_t value) {
    if (value < 0) return;
    names[count] = name;
    formatCount(static_cast<uint32_t>(value), numbers[count++], sizeof(numbers[0]));
  };
  addRow(tr(STR_HOME_BOOKS), snapshot->totalBooks);
  addRow(tr(STR_HOME_READING), snapshot->continueTotal);
  if (named) tiles.drawFitted(UI_10_FONT_ID, body.x, body.y, snapshot->displayName, body.width);
  if (size == Size::S2x2) {
    const int top = named ? 28 : 0;
    tiles.drawFigure(Rect{body.x, body.y + top, body.width, body.height - top - kListHeight - 10}, synced,
                     tr(STR_HOME_SYNC_NOW), FigureSize::Large);
    tiles.drawLedger(Rect{body.x, body.y + body.height - kListHeight, body.width, kListHeight}, names, values, count);
    return;
  }
  const int half = (body.width - 28) / 2;
  tiles.drawFigure(Rect{body.x, body.y, half, body.height}, synced, tr(STR_HOME_SYNC_NOW), FigureSize::Huge);
  tiles.drawLedger(Rect{body.x + half + 28, body.y + body.height - kListHeight, half, kListHeight}, names, values,
                   count);
}

void BookOrbitWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  stops.add(at.rect, kTileRadius, kRingOutset, context.model.hasAccount ? Action::Refresh : Action::OpenLibrary);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::bookOrbit() {
  static constexpr BookOrbitWidget kWidget;
  return kWidget;
}
