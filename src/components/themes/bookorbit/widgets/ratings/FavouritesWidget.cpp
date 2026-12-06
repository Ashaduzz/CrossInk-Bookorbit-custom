// Your favourites: the highest-rated books on the card, with their stars.
#include <I18n.h>

#include "RatingRows.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"
#include "network/BookRatings.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using Ratings = BookOrbitHomeModel::Ratings;

class FavouritesWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void FavouritesWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Ratings& ratings = context.model.ratings;
  const Rect& tile = at.rect;
  if (at.size() == Size::S1x1) {
    if (ratings.favouriteCount == 0) {
      return tiles.drawCell(tile, &icon_home_heart_24, "-", nullptr, tr(STR_HOME_FAVOURITES));
    }
    // The top book's stars as a number ("4.5"), its title under them.
    char stars[BookRatings::STARS_TEXT_LENGTH + 1];
    BookRatings::formatStars(ratings.favourites[0].quarters, stars, sizeof(stars));
    return tiles.drawCell(tile, &icon_home_heart_24, stars, nullptr, ratings.favourites[0].title.c_str());
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_FAVOURITES), &icon_home_heart_24);
  if (ratings.favouriteCount == 0) {
    return tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 44, tr(STR_HOME_NO_RATINGS), tile.width - 2 * kPad);
  }
  BookOrbitHomeRatingRows::drawRows(context, at, ratings.favourites, ratings.favouriteCount);
}

void FavouritesWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                BookOrbitHomeStops& stops) const {
  const Ratings& ratings = context.model.ratings;
  if (ratings.favouriteCount == 0) return;
  if (at.size() == Size::S1x1) return stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenRatedBook, 0);
  BookOrbitHomeRatingRows::addRowStops(at, ratings.favouriteCount, Action::OpenRatedBook, stops);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::favourites() {
  static constexpr FavouritesWidget kWidget;
  return kWidget;
}
