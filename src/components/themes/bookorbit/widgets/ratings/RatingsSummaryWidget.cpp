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
using BookOrbitHomeLayout::kPad;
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
  if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_stars_24, average, nullptr, rated);

  tiles.drawTileHeader(tile, tr(STR_HOME_RATINGS_SUMMARY), &icon_home_stars_24);
  if (ratings.rated == 0) {
    return tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 44, tr(STR_HOME_NO_RATINGS), tile.width - 2 * kPad);
  }
  char averageLabel[32];
  snprintf(averageLabel, sizeof(averageLabel), tr(STR_HOME_AVERAGE_FORMAT), average);
  tiles.drawRightAligned(UI_10_FONT_ID, tile.x + tile.width - kPad, tile.y + 7, averageLabel, true);

  // One bar a star, 1 to 5.
  uint32_t counts[5];
  for (int i = 0; i < 5; i++) counts[i] = ratings.byStars[i];
  const Rect chart{tile.x + kPad, tile.y + 36, tile.width - 2 * kPad, tile.height - 36 - 4};
  const char* digits = tr(STR_HOME_STAR_DIGITS);
  if (size == Size::S2x1 || size == Size::S4x1) {
    tiles.drawColumnChart(chart, counts, 5, -1, digits, size == Size::S4x1 ? 40 : 22);
    return;
  }
  tiles.drawColumnChart(Rect{chart.x, chart.y, chart.width, chart.height - 26}, counts, 5, -1, digits, 40, true);
  tiles.drawTileFooter(tile, rated);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::ratingsSummary() {
  static constexpr RatingsSummaryWidget kWidget;
  return kWidget;
}
