// The server's yearly goal and the pace toward it, or the books finished here without one.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "activities/reader/GlobalReadingStats.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using FigureSize = BookType::FigureSize;
using BookOrbitHomeText::formatCount;

// The goal's progress, and where in its year today falls. False outside the goal's year,
// when there is no pace to keep.
bool goalYearFraction(const BookOrbitHomeModel& model, float& fraction, uint32_t& paceBooks) {
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  if (!model.hasToday || model.today.date.year != snapshot->goalYear) return false;
  ReadingStatsDate newYear;
  newYear.year = model.today.date.year;
  newYear.month = 1;
  newYear.day = 1;
  const uint32_t dayOfYear = readingStatsDayIndex(model.today.date) - readingStatsDayIndex(newYear) + 1;
  const uint32_t daysInYear = isLeapYear(model.today.date.year) ? 366u : 365u;
  fraction = static_cast<float>(dayOfYear) / static_cast<float>(daysInYear);
  paceBooks = static_cast<uint32_t>(std::max<int32_t>(0, model.reading.goalCompleted)) * daysInYear / dayOfYear;
  return true;
}

// A box per book of the goal, filled once read. False when the boxes would be too small
// to tell apart, for the caller to draw a bar instead.
bool drawGoalBoxes(const BookOrbitHomePageContext& context, const Rect& area, const int goal, const int completed) {
  constexpr int kMinPitch = 10;
  constexpr int kMaxPitch = 36;
  int pitch = 0;
  int columns = 1;
  for (int count = 1; count <= goal; count++) {
    const int rows = (goal + count - 1) / count;
    const int candidate = std::min(area.width / count, area.height / rows);
    if (candidate > pitch) {
      pitch = candidate;
      columns = count;
    }
  }
  if (pitch < kMinPitch) return false;
  pitch = std::min(pitch, kMaxPitch);
  const int size = pitch - std::max(3, pitch / 6);
  for (int i = 0; i < goal; i++) {
    const int x = area.x + (i % columns) * pitch;
    const int y = area.y + (i / columns) * pitch;
    if (i < completed) {
      context.renderer.fillRoundedRect(x, y, size, size, 3, Color::Black);
    } else {
      context.renderer.drawRoundedRect(x, y, size, size, 1, 3, true);
    }
  }
  return true;
}

// The goal's bar, with a tick where the year has got to.
void drawGoalBar(const BookOrbitHomePageContext& context, const int x, const int y, const int width,
                 const float progress, const float yearFraction) {
  constexpr int kHeight = 10;
  context.tiles.drawProgressBar(x, y, width, kHeight, progress);
  if (yearFraction <= 0.0f) return;
  const int tickX = x + static_cast<int>(static_cast<float>(width - 1) * std::min(1.0f, yearFraction));
  context.renderer.fillRect(tickX - 1, y - 4, 3, kHeight + 8);
}

class GoalWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void GoalWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  const Size size = at.size();
  if (!snapshot || snapshot->goalBooks <= 0) {
    char value[12];
    formatCount(model.data.stats ? model.data.stats->completedBooks : 0, value, sizeof(value));
    if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_trophy_24, value, tr(STR_HOME_FINISHED));
    char books[32];
    snprintf(books, sizeof(books), "%s %s", value, tr(STR_HOME_BOOKS));
    tiles.drawFigure(tiles.drawTile(tile, tr(STR_HOME_FINISHED), &icon_home_trophy_24), books,
                     tr(STR_HOME_ON_THIS_DEVICE), at.rows >= 2 ? FigureSize::Giant : FigureSize::Large);
    return;
  }

  const int32_t completed = model.reading.goalCompleted;
  const int goal = snapshot->goalBooks;
  char title[32];
  snprintf(title, sizeof(title), tr(STR_HOME_GOAL_FORMAT), static_cast<unsigned>(snapshot->goalYear));
  char value[24];
  snprintf(value, sizeof(value), "%ld/%d", static_cast<long>(completed), goal);
  if (size == Size::S1x1) return tiles.drawCell(tile, &icon_home_trophy_24, value, title);

  const Rect body = tiles.drawTile(tile, title, &icon_home_trophy_24);
  float yearFraction = 0.0f;
  uint32_t paceBooks = 0;
  char pace[32] = "";
  if (goalYearFraction(model, yearFraction, paceBooks)) {
    snprintf(pace, sizeof(pace), tr(STR_HOME_ON_PACE_FORMAT), static_cast<unsigned>(paceBooks));
  }
  const char* caption = pace[0] != '\0' ? pace : tr(STR_HOME_BOOKS);
  const float progress = static_cast<float>(completed) / static_cast<float>(goal);
  if (at.rows < 2) {
    const int figureWidth = size == Size::S4x1 ? body.width / 2 - 16 : body.width;
    tiles.drawFigure(Rect{body.x, body.y, figureWidth, body.height}, value, caption, FigureSize::Large);
    if (size != Size::S4x1) return;
    const int barX = body.x + body.width / 2;
    drawGoalBar(context, barX, body.y + body.height / 2 - 5, body.width / 2, progress, yearFraction);
    return;
  }
  // The figure and the pace over a box a book, or a bar when the boxes would be specks.
  constexpr int kFigureHeight = 66;
  tiles.drawFigure(Rect{body.x, body.y, body.width, kFigureHeight}, value, caption, FigureSize::Huge);
  const Rect boxes{body.x, body.y + kFigureHeight + 12, body.width, body.height - kFigureHeight - 12};
  if (!drawGoalBoxes(context, boxes, goal, completed)) {
    drawGoalBar(context, boxes.x, boxes.y + boxes.height / 2, boxes.width, progress, yearFraction);
  }
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::goal() {
  static constexpr GoalWidget kWidget;
  return kWidget;
}
