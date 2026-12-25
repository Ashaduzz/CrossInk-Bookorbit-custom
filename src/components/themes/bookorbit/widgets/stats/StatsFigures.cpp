#include "StatsFigures.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "fontIds.h"

namespace BookOrbitHomeStatsFigures {
namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeText::formatHours;

using FigureSize = BookType::FigureSize;

// The figures that are known, in their order.
int knownFigures(const Figures& figures, const char** values, const char** labels) {
  int count = 0;
  for (int i = 0; i < figures.count; i++) {
    if (strcmp(figures.values[i], "-") == 0) continue;
    values[count] = figures.values[i];
    labels[count++] = figures.labels[i];
  }
  return count;
}

}  // namespace

void addRecords(const BookOrbitHomeModel& model, Figures& figures) {
  const GlobalReadingStats& stats = *model.data.stats;
  formatHours(stats.totalReadingSeconds / 3600u, figures.add(tr(STR_HOME_TOTAL_TIME)), 16);
  char* pages = figures.add(tr(STR_HOME_PAGES));
  if (stats.totalPagesTurned >= 1000u) {
    snprintf(pages, 16, "%luk", static_cast<unsigned long>(stats.totalPagesTurned / 1000u));
  } else {
    snprintf(pages, 16, "%lu", static_cast<unsigned long>(stats.totalPagesTurned));
  }
  snprintf(figures.add(tr(STR_HOME_BOOKS_FINISHED)), 16, "%lu", static_cast<unsigned long>(stats.completedBooks));
  snprintf(figures.add(tr(STR_HOME_BEST_STREAK)), 16, "%u", static_cast<unsigned>(model.reading.longestStreak));
}

void addActivity(const BookOrbitHomeModel& model, Figures& figures) {
  const GlobalReadingStats& stats = *model.data.stats;
  snprintf(figures.add(tr(STR_HOME_SESSIONS)), 16, "%lu", static_cast<unsigned long>(stats.totalSessions));
  char* perSession = figures.add(tr(STR_HOME_PER_SESSION));
  snprintf(perSession, 16, "-");
  if (stats.totalSessions > 0) {
    formatCompactReadingDuration(stats.totalReadingSeconds / stats.totalSessions, perSession, 16);
  }
  const uint32_t pagesPerTenMinutes =
      stats.totalReadingSeconds > 60u
          ? static_cast<uint32_t>(static_cast<uint64_t>(stats.totalPagesTurned) * 600u / stats.totalReadingSeconds)
          : 0;
  snprintf(figures.add(tr(STR_HOME_PAGES_PER_MIN)), 16, "%lu.%lu", static_cast<unsigned long>(pagesPerTenMinutes / 10u),
           static_cast<unsigned long>(pagesPerTenMinutes % 10u));
  snprintf(figures.add(tr(STR_HOME_DAYS_READ)), 16, "%u", static_cast<unsigned>(model.reading.yearDaysRead));
}

constexpr int kListRow = 32;  // a row of the list in a square tile

void drawFigures(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const char* name,
                 const freeink::Icon* icon, const Figures& figures) {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const char* values[Figures::kMax];
  const char* labels[Figures::kMax];
  const int count = knownFigures(figures, values, labels);
  const Size size = at.size();
  if (size == Size::S1x1) {
    return count > 0 ? tiles.drawCell(tile, icon, values[0], labels[0]) : tiles.drawCell(tile, icon, nullptr, name);
  }
  const Rect body = tiles.drawTile(tile, name, icon);
  if (count == 0) return tiles.drawNote(body, tr(STR_HOME_NOTHING_YET));
  switch (size) {
    case Size::S1x1:
    case Size::S2x1:
      if (figures.note[0] != '\0' || count == 1) {
        tiles.drawFigure(body, values[0], figures.note[0] != '\0' ? figures.note : labels[0], FigureSize::Large);
        return;
      }
      return tiles.drawFigureRow(body, values, labels, 2, FigureSize::Large);
    case Size::S4x1:
      return tiles.drawFigureRow(body, values, labels, std::min(count, 4), FigureSize::Large);
    case Size::S2x2: {
      // The list along the bottom, the first figure as large as the rest allows over it.
      const int listHeight = std::min((count - 1) * kListRow, body.height * 3 / 5);
      const int gap = listHeight > 0 ? 12 : 0;
      tiles.drawFigure(Rect{body.x, body.y, body.width, body.height - listHeight - gap}, values[0], labels[0],
                       FigureSize::Giant);
      return tiles.drawLedger(Rect{body.x, body.y + body.height - listHeight, body.width, listHeight}, labels + 1,
                              values + 1, count - 1);
    }
    case Size::S4x2:
      break;
  }
  if (count > 5) {
    const int rowHeight = body.height / 2 - 4;
    const int columns = (count + 1) / 2;
    const int below = count - columns;
    // The lower row's figures stand under the upper one's.
    const int belowWidth = body.width * below / columns;
    tiles.drawFigureRow(Rect{body.x, body.y, body.width, rowHeight}, values, labels, columns, FigureSize::Large);
    return tiles.drawFigureRow(Rect{body.x, body.y + body.height - rowHeight, belowWidth, rowHeight}, values + columns,
                               labels + columns, below, FigureSize::Large);
  }
  // The first figure at the left, the rest in a list beside it.
  const int half = body.width * 9 / 20;
  tiles.drawFigure(Rect{body.x, body.y, half, body.height}, values[0], labels[0], FigureSize::Giant);
  const int listX = body.x + half + 24;
  const int listHeight = std::min((count - 1) * 36, body.height);
  tiles.drawLedger(Rect{listX, body.y + body.height - listHeight, body.x + body.width - listX, listHeight}, labels + 1,
                   values + 1, count - 1);
}

}  // namespace BookOrbitHomeStatsFigures
