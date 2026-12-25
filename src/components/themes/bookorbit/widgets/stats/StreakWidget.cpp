// The days read in a row: the last seven as dots, the last weeks as a calendar.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "components/icons/streak.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeText::copyInitial;
using FigureSize = BookType::FigureSize;

constexpr int kDotRadius = 7;

// The last seven days as dots across width, filled when read; initials under them when
// asked for.
void drawSevenDots(const BookOrbitHomePageContext& context, const int x, const int width, const int centerY,
                   const bool withInitials) {
  const float step = static_cast<float>(width - 2 * kDotRadius) / 6.0f;
  char initials[32] = {};
  if (withInitials) BookOrbitHomeText::copyLastSevenInitials(context.model.dayOfWeek(), initials, sizeof(initials));
  for (int i = 0; i < 7; i++) {
    const int left = x + static_cast<int>(static_cast<float>(i) * step + 0.5f);
    context.tiles.drawDot(left, centerY - kDotRadius, kDotRadius,
                          (context.model.reading.lastSevenDays & (1u << i)) != 0);
    if (!withInitials) continue;
    char initial[5];
    copyInitial(initials, i, initial, sizeof(initial));
    context.tiles.drawCentered(SMALL_FONT_ID, left + kDotRadius, centerY + kDotRadius + 2, initial);
  }
}

// The last weeks as rows of days, Monday first under their initials, a dot per day that
// fills once read.
void drawCalendar(const BookOrbitHomePageContext& context, const Rect& area, const int weeks) {
  const BookOrbitHomeReadingData& reading = context.model.reading;
  constexpr int kLabelHeight = 21;
  const int columnPitch = area.width / 7;
  const int rowPitch = (area.height - kLabelHeight) / weeks;
  const int radius = std::min(kDotRadius, (std::min(columnPitch, rowPitch) - 5) / 2);
  const char* initials = tr(STR_HOME_WEEKDAY_INITIALS);
  for (int day = 0; day < 7; day++) {
    char initial[5];
    copyInitial(initials, day, initial, sizeof(initial));
    const int centerX = area.x + day * columnPitch + columnPitch / 2;
    context.tiles.drawCentered(SMALL_FONT_ID, centerX, area.y, initial);
  }
  if (reading.yearCellCount == 0) return;
  // The heatmap's window starts on a Monday, so its weeks are calendar weeks.
  const int lastWeek = (reading.yearCellCount - 1) / 7;
  for (int row = 0; row < weeks; row++) {
    const int week = lastWeek - (weeks - 1 - row);
    if (week < 0) continue;
    const int centerY = area.y + kLabelHeight + row * rowPitch + rowPitch / 2;
    for (int day = 0; day < 7; day++) {
      const int cell = week * 7 + day;
      if (cell >= reading.yearCellCount) break;
      const int centerX = area.x + day * columnPitch + columnPitch / 2;
      context.tiles.drawDot(centerX - radius, centerY - radius, radius, reading.yearLevel(cell) > 0);
    }
  }
}

class StreakWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void StreakWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeReadingData& reading = context.model.reading;
  char days[24];
  snprintf(days, sizeof(days), "%u %s", static_cast<unsigned>(reading.streak),
           reading.streak == 1 ? tr(STR_HOME_DAY) : tr(STR_HOME_DAYS));
  const Size size = at.size();
  if (size == Size::S1x1) {
    tiles.drawCell(tile, nullptr, days, tr(STR_HOME_STREAK));
    tiles.drawStatsIcon(StreakIcon, tile.x + kPad - 2, tile.y + 9);
    return;
  }
  // Room for the flame, which is not one of the tiles' own icons.
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_STREAK));
  tiles.drawStatsIcon(StreakIcon, tile.x + tile.width - kPad - kIconSize + 2, tile.y + 7);

  char longest[8];
  snprintf(longest, sizeof(longest), "%u", static_cast<unsigned>(reading.longestStreak));
  const char* values[] = {days, longest};
  const char* labels[] = {tr(STR_HOME_IN_A_ROW), tr(STR_HOME_BEST_STREAK)};
  switch (size) {
    case Size::S1x1:
    case Size::S2x1: {
      constexpr int kDotsHeight = 2 * kDotRadius + 12;
      tiles.drawFigure(Rect{body.x, body.y, body.width, body.height - kDotsHeight + 2}, days, nullptr,
                       FigureSize::Large);
      drawSevenDots(context, body.x, body.width, body.y + body.height - kDotRadius - 3, false);
      return;
    }
    case Size::S4x1:
      tiles.drawFigureRow(Rect{body.x, body.y, body.width / 2 - 16, body.height}, values, labels, 2, FigureSize::Large);
      drawSevenDots(context, body.x + body.width / 2, body.width / 2, body.y + 18, true);
      return;
    case Size::S2x2: {
      constexpr int kFigureHeight = 58;
      tiles.drawFigureRow(Rect{body.x, body.y, body.width, kFigureHeight}, values, labels, 2, FigureSize::Large);
      const int top = kFigureHeight + 8;
      drawCalendar(context, Rect{body.x, body.y + top, body.width, body.height - top}, 4);
      return;
    }
    case Size::S4x2: {
      const int left = body.width * 2 / 5;
      constexpr int kListHeight = 60;
      tiles.drawFigure(Rect{body.x, body.y, left, body.height - kListHeight - 14}, days, tr(STR_HOME_IN_A_ROW),
                       FigureSize::Giant);
      char daysRead[8];
      snprintf(daysRead, sizeof(daysRead), "%u", static_cast<unsigned>(reading.yearDaysRead));
      const char* listValues[] = {longest, daysRead};
      const char* listNames[] = {tr(STR_HOME_BEST_STREAK), tr(STR_HOME_DAYS_READ)};
      tiles.drawLedger(Rect{body.x, body.y + body.height - kListHeight, left, kListHeight}, listNames, listValues, 2);
      const int calendarX = body.x + left + 28;
      drawCalendar(context, Rect{calendarX, body.y, body.x + body.width - calendarX, body.height}, 8);
      return;
    }
  }
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::streak() {
  static constexpr StreakWidget kWidget;
  return kWidget;
}
