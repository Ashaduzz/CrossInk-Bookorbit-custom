// Gathering dust: books started and not read for a month or more, the longest first.
#include <I18n.h>

#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "components/themes/bookorbit/widgets/stats/BookRows.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using CardBooks = BookOrbitHomeCardBooks;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

class GatheringDustWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void GatheringDustWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const CardBooks& books = model.cardBooks;
  // Without the date nothing can be a month old.
  const bool known = books.indexed && model.hasToday;
  if (at.size() == Size::S1x1) {
    char count[12];
    snprintf(count, sizeof(count), "%u", static_cast<unsigned>(books.dusty));
    return tiles.drawCell(tile, &icon_home_clock_24, known ? count : nullptr, tr(STR_HOME_DUSTY));
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_GATHERING_DUST), &icon_home_clock_24);
  if (!known || books.dustCount == 0) {
    const char* why = !books.indexed    ? tr(STR_HOME_OPEN_LIBRARY)
                      : !model.hasToday ? tr(STR_BATTERY_NOT_ENOUGH_DATA)
                                        : tr(STR_HOME_NO_DUST);
    return tiles.drawNote(body, why);
  }
  const char* titles[CardBooks::kDust] = {};
  char days[CardBooks::kDust][12];
  const char* figures[CardBooks::kDust] = {};
  for (int i = 0; i < books.dustCount; i++) {
    titles[i] = books.dust[i].title.c_str();
    snprintf(days[i], sizeof(days[i]), tr(STR_HOME_DAYS_SHORT_FORMAT), static_cast<unsigned>(books.dust[i].days));
    figures[i] = days[i];
  }
  BookOrbitHomeBookRows::drawTitleRows(context, at, titles, figures, books.dustCount);
}

void GatheringDustWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                   BookOrbitHomeStops& stops) const {
  const BookOrbitHomeModel& model = context.model;
  const CardBooks& books = model.cardBooks;
  if (!model.hasToday || books.dustCount == 0) return;
  if (at.size() == Size::S1x1) {
    stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenCardBook, CardBooks::kDustArg);
    return;
  }
  BookOrbitHomeBookRows::addActionRows(at, Action::OpenCardBook, CardBooks::kDustArg, books.dustCount, stops);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::gatheringDust() {
  static constexpr GatheringDustWidget kWidget;
  return kWidget;
}
