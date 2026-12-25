// Rate these: finished books with no rating yet. Selecting one opens the star picker.
#include <I18n.h>

#include <cstdio>

#include "RatingRows.h"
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
using Ratings = BookOrbitHomeModel::Ratings;

class RateTheseWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void RateTheseWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Ratings& ratings = context.model.ratings;
  const Rect& tile = at.rect;
  char count[8];
  snprintf(count, sizeof(count), "%u", static_cast<unsigned>(ratings.toRateTotal));
  if (at.size() == Size::S1x1) return tiles.drawCell(tile, &icon_home_star_24, count, tr(STR_HOME_TO_RATE));
  if (ratings.toRateCount == 0) {
    return tiles.drawNote(tiles.drawTile(tile, tr(STR_HOME_RATE_THESE), &icon_home_star_24), tr(STR_HOME_ALL_RATED));
  }
  tiles.drawTileWith(tile, tr(STR_HOME_RATE_THESE), count);
  BookOrbitHomeRatingRows::drawRows(context, at, ratings.toRate, ratings.toRateCount);
}

void RateTheseWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  const Ratings& ratings = context.model.ratings;
  if (ratings.toRateCount == 0) return;
  if (at.size() == Size::S1x1) return stops.add(at.rect, kTileRadius, kRingOutset, Action::RateBook, 0);
  BookOrbitHomeRatingRows::addRowStops(at, ratings.toRateCount, Action::RateBook, stops);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::rateThese() {
  static constexpr RateTheseWidget kWidget;
  return kWidget;
}
