#include "LinkTile.h"

#include <cstdio>

namespace BookOrbitHomeLinkTile {

void drawLinkBody(const BookOrbitHomePageContext& context, const Rect& area, const char* title,
                  const freeink::Icon& icon, const int32_t value, const char* unit, const char* detail,
                  const BookOrbitHomeTiles::FigureSize largest) {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Rect body = tiles.drawTileName(area, title, &icon);
  if (value < 0) {
    if (detail != nullptr) tiles.drawCaption(body, detail);
    return;
  }
  char number[24];
  snprintf(number, sizeof(number), unit != nullptr ? "%ld %s" : "%ld", static_cast<long>(value), unit);
  tiles.drawFigure(body, number, detail, largest);
}

void drawLink(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const char* title,
              const freeink::Icon& icon, const int32_t value, const char* unit, const char* detail) {
  const Rect& tile = at.rect;
  if (at.size() == BookOrbitHomeSize::S1x1) {
    char number[12];
    snprintf(number, sizeof(number), "%ld", static_cast<long>(value));
    return context.tiles.drawCell(tile, &icon, value >= 0 ? number : nullptr, title);
  }
  context.tiles.drawTileFrame(tile);
  drawLinkBody(context, tile, title, icon, value, unit, detail,
               at.rows >= 2 ? BookOrbitHomeTiles::FigureSize::Giant : BookOrbitHomeTiles::FigureSize::Large);
}

}  // namespace BookOrbitHomeLinkTile
