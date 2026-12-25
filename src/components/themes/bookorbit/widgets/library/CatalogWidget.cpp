// The server's catalog: its books and collections, then links to its authors and series
// in the larger sizes.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "LinkTile.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeLinkTile::drawLink;
using BookOrbitHomeLinkTile::drawLinkBody;

// Parts of a tile that open different things: inset so that their rings stay inside it.
Rect linkPart(const Rect& part) { return Rect{part.x + 4, part.y + 4, part.width - 8, part.height - 8}; }

void formatCollections(const BookOrbitHomeSnapshot& snapshot, char* out, const size_t outSize) {
  snprintf(out, outSize, tr(STR_HOME_COLLECTIONS_FORMAT),
           static_cast<unsigned>(std::max<int32_t>(0, snapshot.collections)));
}

// The catalog's parts side by side in a band, or the catalog over its authors and
// series in a full tile.
void catalogParts(const BookOrbitHomeTile& at, Rect parts[3]) {
  const Rect& tile = at.rect;
  if (at.size() == Size::S4x1) {
    const int width = tile.width / 3;
    for (int i = 0; i < 3; i++)
      parts[i] = Rect{tile.x + i * width, tile.y, i == 2 ? tile.width - 2 * width : width, tile.height};
    return;
  }
  const int half = tile.height / 2;
  parts[0] = Rect{tile.x, tile.y, tile.width, half};
  parts[1] = Rect{tile.x, tile.y + half, tile.width / 2, tile.height - half};
  parts[2] = Rect{tile.x + tile.width / 2, tile.y + half, tile.width - tile.width / 2, tile.height - half};
}

bool catalogHasParts(const Size size) { return size == Size::S4x1 || size == Size::S4x2; }

class CatalogWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void CatalogWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSnapshot* snapshot = context.model.snapshot.get();
  if (!snapshot) {
    if (at.size() == Size::S1x1) return tiles.drawCell(tile, &icon_home_books_24, nullptr, tr(STR_HOME_CATALOG));
    return tiles.drawNote(tiles.drawTile(tile, tr(STR_HOME_CATALOG), &icon_home_books_24), tr(STR_HOME_NOT_SYNCED));
  }
  char collections[32];
  formatCollections(*snapshot, collections, sizeof(collections));
  const Size size = at.size();
  if (!catalogHasParts(size)) {
    if (size != Size::S2x2) {
      return drawLink(context, at, tr(STR_HOME_CATALOG), icon_home_books_24, snapshot->totalBooks, tr(STR_HOME_BOOKS),
                      collections);
    }
    // The books over what else the catalog is browsed by.
    const Rect body = tiles.drawTile(tile, tr(STR_HOME_CATALOG), &icon_home_books_24);
    char books[24] = "";
    if (snapshot->totalBooks >= 0) {
      snprintf(books, sizeof(books), "%ld %s", static_cast<long>(snapshot->totalBooks), tr(STR_HOME_BOOKS));
    }
    constexpr int kListHeight = 64;
    tiles.drawFigure(Rect{body.x, body.y, body.width, body.height - kListHeight - 12}, books, collections,
                     BookOrbitHomeTiles::FigureSize::Giant);
    const char* names[2] = {};
    char numbers[2][12];
    const char* values[2] = {numbers[0], numbers[1]};
    int count = 0;
    const auto addRow = [&](const char* name, const int32_t value) {
      if (value < 0) return;
      names[count] = name;
      snprintf(numbers[count++], sizeof(numbers[0]), "%ld", static_cast<long>(value));
    };
    addRow(tr(STR_HOME_AUTHORS), snapshot->authors);
    addRow(tr(STR_HOME_SERIES), snapshot->series);
    tiles.drawLedger(Rect{body.x, body.y + body.height - kListHeight, body.width, kListHeight}, names, values, count);
    return;
  }

  tiles.drawTileFrame(tile);
  Rect parts[3];
  catalogParts(at, parts);
  for (int i = 1; i < 3; i++) {
    const Rect& part = parts[i];
    if (size == Size::S4x1 || i == 2) {
      renderer.drawLine(part.x, part.y + 12, part.x, part.y + part.height - 12);
    } else {
      renderer.drawLine(tile.x + kPad, part.y, tile.x + tile.width - kPad - 1, part.y);
    }
  }
  drawLinkBody(context, parts[0], tr(STR_HOME_CATALOG), icon_home_books_24, snapshot->totalBooks, tr(STR_HOME_BOOKS),
               collections);
  drawLinkBody(context, parts[1], tr(STR_HOME_AUTHORS), icon_home_authors_24, snapshot->authors, nullptr,
               tr(STR_BROWSE));
  drawLinkBody(context, parts[2], tr(STR_HOME_SERIES), icon_home_series_24, snapshot->series, nullptr, tr(STR_BROWSE));
}

void CatalogWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                             BookOrbitHomeStops& stops) const {
  if (!catalogHasParts(at.size())) return stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenCatalog);
  Rect parts[3];
  catalogParts(at, parts);
  const Action actions[] = {Action::OpenCatalog, Action::OpenAuthors, Action::OpenSeries};
  for (int i = 0; i < 3; i++) stops.add(linkPart(parts[i]), 6, 0, actions[i]);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::catalog() {
  static constexpr CatalogWidget kWidget;
  return kWidget;
}
