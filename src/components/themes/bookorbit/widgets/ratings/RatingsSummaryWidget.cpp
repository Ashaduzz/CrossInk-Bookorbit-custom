// Ratings summary: how many books on the card are rated, their average, and how many got
// each number of stars.
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using FigureSize = BookType::FigureSize;
using Ratings = BookOrbitHomeModel::Ratings;

class RatingsSummaryWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void RatingsSummaryWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Ratings& ratings = context.model.ratings;
  const Rect& tile = at.rect;
  // The average in stars to one decimal, from quarter stars: "4.2".
  char average[8] = "-";
  if (ratings.rated > 0) {
    const uint32_t tenths = (ratings.quarterSum * 10u + ratings.rated * 2u) / (ratings.rated * 4u);
    snprintf(average, sizeof(average), "%lu.%lu", static_cast<unsigned long>(tenths / 10u),
             static_cast<unsigned long>(tenths % 10u));
  }
  char rated[24];
  snprintf(rated, sizeof(rated), tr(STR_HOME_RATED_FORMAT), static_cast<unsigned>(ratings.rated));
  const Size size = at.size();
  if (ratings.rated == 0) {
    if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_stars_24, nullptr, tr(STR_HOME_RATINGS));
    return tiles.drawNote(tiles.drawTile(tile, tr(STR_HOME_RATINGS), &icon_home_stars_24), tr(STR_HOME_NO_RATINGS));
  }
  if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_stars_24, average, rated);

  // One bar a star, 1 to 5.
  uint32_t counts[5];
  for (int i = 0; i < 5; i++) counts[i] = ratings.byStars[i];
  const char* digits = tr(STR_HOME_STAR_DIGITS);
  if (at.rows < 2) {
    // The average takes the icon's place at the name's right.
    const Rect body = tiles.drawTileWith(tile, tr(STR_HOME_RATINGS), average);
    tiles.drawColumnChart(Rect{body.x, body.y + 2, body.width, body.height + 2}, counts, 5, -1, digits, 40,
                          size == Size::S4x1);
    return;
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_RATINGS_SUMMARY), &icon_home_stars_24);
  char fullAverage[32];
  snprintf(fullAverage, sizeof(fullAverage), tr(STR_HOME_AVERAGE_FORMAT), average);
  constexpr int kFigureHeight = 62;
  tiles.drawFigure(Rect{body.x, body.y, body.width, kFigureHeight}, fullAverage, rated, FigureSize::Huge);
  const int chartTop = body.y + kFigureHeight + 8;
  tiles.drawColumnChart(Rect{body.x, chartTop, body.width, body.y + body.height + 4 - chartTop}, counts, 5, -1, digits,
                        40, true);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::ratingsSummary() {
  static constexpr RatingsSummaryWidget kWidget;
  return kWidget;
}
