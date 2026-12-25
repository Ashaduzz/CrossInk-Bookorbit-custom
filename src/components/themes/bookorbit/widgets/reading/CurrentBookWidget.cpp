// The book being read: its cover and progress, with its title, author and time left as
// the tile grows.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "activities/reader/BookReadingStats.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::heroCoverRect;
using BookOrbitHomeLayout::kBookPad;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::squareHeroCoverRect;
using BookOrbitHomeText::bookTitle;
using BookOrbitHomeText::formatPercent;

using FigureSize = BookType::FigureSize;

constexpr int kBookRadius = 12;

// The current book's time left, from the forecast or else the book's own stats, without
// "left" where that would not fit maxWidth. False when neither knows.
bool formatTimeLeft(const BookOrbitHomePageContext& context, const int maxWidth, char* out, const size_t outSize) {
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeReadingData& reading = model.reading;
  const BookReadingStats* stats = model.data.currentBookStats;
  if (!reading.hasForecast && (stats == nullptr || stats->estimatedTimeLeftSeconds == 0)) return false;
  char duration[16];
  formatCompactReadingDuration(reading.hasForecast ? reading.estimatedSecondsLeft : stats->estimatedTimeLeftSeconds,
                               duration, sizeof(duration));
  snprintf(out, outSize, tr(STR_HOME_LEFT_FORMAT), duration);
  if (context.renderer.getTextWidth(SMALL_FONT_ID, out) > maxWidth) snprintf(out, outSize, "%s", duration);
  return true;
}

// A white bar across width with the percentage at its end, on the current book's black.
void drawBookProgress(const BookOrbitHomePageContext& context, const int x, const int barY, const int width,
                      const float progress) {
  char percent[8];
  formatPercent(progress, percent, sizeof(percent));
  const int percentWidth = BookType::figureWidth(context.renderer, percent, FigureSize::Small);
  context.tiles.drawProgressBar(x, barY, width - percentWidth - 12, 8, progress / 100.0f, false);
  // The digits centred on the bar.
  const int bottom = barY + 4 + BookType::figureHeight(FigureSize::Small) / 2 + 2;
  context.tiles.drawFigure(Rect{x + width - percentWidth, bottom - 24, percentWidth, 24}, percent, nullptr,
                           FigureSize::Small, false);
}

// The whole tile: the cover, the title over two lines, the author and chapter, then the
// progress, a Resume pill and the time left.
void drawBookFull(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot, const RecentBook& book) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSource& data = context.model.data;
  tiles.drawCover(book, slot, true);

  const int x = slot.x + slot.width + 16;
  const int width = tile.x + tile.width - 14 - x;
  constexpr int pillHeight = 36;
  const int pillY = tile.y + tile.height - kBookPad - pillHeight;
  int y = tiles.drawBookTitle(BOOK_14_FONT_ID, Rect{x, slot.y - 4, width, 80}, bookTitle(book), 2, false) + 3;
  if (!book.author.empty()) {
    tiles.drawFitted(UI_10_FONT_ID, x, y, book.author.c_str(), width, false, false);
    y += 26;
  }
  if (data.chapterTitle != nullptr && !data.chapterTitle->empty()) {
    tiles.drawFitted(SMALL_FONT_ID, x, y, data.chapterTitle->c_str(), width, false, false);
  }
  if (data.currentBookProgress >= 0.0f) drawBookProgress(context, x, pillY - 23, width, data.currentBookProgress);

  const char* resume = tr(STR_HOME_RESUME);
  const int pillWidth = renderer.getTextWidth(UI_10_FONT_ID, resume, EpdFontFamily::BOLD) + 34;
  renderer.fillRoundedRect(x, pillY, pillWidth, pillHeight, pillHeight / 2, Color::White);
  tiles.drawFitted(UI_10_FONT_ID, x + 17, pillY + 5, resume, pillWidth - 34, true);

  char left[32];
  const int leftX = x + pillWidth + 12;
  if (formatTimeLeft(context, x + width - leftX, left, sizeof(left))) {
    tiles.drawFitted(SMALL_FONT_ID, leftX, pillY + 8, left, x + width - leftX, false, false);
  }
}

// The cover over the title and author, beside the percentage, its bar and the time left.
void drawBookSquare(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot,
                    const RecentBook& book) {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSource& data = context.model.data;
  tiles.drawCover(book, slot, true);

  const int x = slot.x + slot.width + 12;
  const int width = tile.x + tile.width - kBookPad - x;
  const int barY = slot.y + slot.height - 38;
  if (data.currentBookProgress >= 0.0f) {
    char percent[8];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    tiles.drawFigure(Rect{x, slot.y, width, barY - 10 - slot.y}, percent, nullptr, FigureSize::Huge, false);
    tiles.drawProgressBar(x, barY, width, 8, data.currentBookProgress / 100.0f, false);
  }
  char left[32];
  if (formatTimeLeft(context, width, left, sizeof(left))) {
    tiles.drawFitted(SMALL_FONT_ID, x, slot.y + slot.height - 22, left, width, false, false);
  }

  const int textWidth = tile.width - 2 * kBookPad;
  const int y = slot.y + slot.height + 4;
  tiles.drawBookTitle(BOOK_10_FONT_ID, Rect{tile.x + kBookPad, y, textWidth, 30}, bookTitle(book), 1, false);
  if (!book.author.empty()) {
    tiles.drawFitted(SMALL_FONT_ID, tile.x + kBookPad, y + 27, book.author.c_str(), textWidth, false, false);
  }
}

// One row of the grid: the cover beside the title, the author, the chapter and time left
// when the tile is wide, and the progress along the bottom.
void drawBookBand(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot, const RecentBook& book,
                  const bool wide) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSource& data = context.model.data;
  tiles.drawCover(book, slot, true);

  const int x = slot.x + slot.width + 12;
  const int width = tile.x + tile.width - kBookPad - x;
  if (!wide) {
    tiles.drawBookTitle(BOOK_10_FONT_ID, Rect{x, tile.y + 8, width, 60}, bookTitle(book), 2, false);
  } else {
    int y = tiles.drawBookTitle(BOOK_12_FONT_ID, Rect{x, tile.y + 5, width, 34}, bookTitle(book), 1, false);
    // The author and the time left on one line, or the chapter without an author.
    const bool hasChapter = data.chapterTitle != nullptr && !data.chapterTitle->empty();
    const char* words = !book.author.empty() ? book.author.c_str() : hasChapter ? data.chapterTitle->c_str() : "";
    int wordsWidth = width;
    char left[32];
    if (formatTimeLeft(context, width / 2, left, sizeof(left))) {
      wordsWidth -= renderer.getTextWidth(SMALL_FONT_ID, left) + 12;
      tiles.drawRightAligned(SMALL_FONT_ID, x + width, y + 1, left, false, false);
    }
    tiles.drawFitted(SMALL_FONT_ID, x, y + 1, words, wordsWidth, false, false);
  }
  if (data.currentBookProgress >= 0.0f) {
    drawBookProgress(context, x, tile.y + tile.height - kBookPad - 10, width, data.currentBookProgress);
  }
}

// The cover, and the progress as a bar running up beside it.
void drawBookCell(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot, const RecentBook& book) {
  GfxRenderer& renderer = context.renderer;
  context.tiles.drawCover(book, slot, true);
  const float progress = context.model.data.currentBookProgress;
  if (progress < 0.0f) return;
  constexpr int kBarWidth = 8;
  const int x = (slot.x + slot.width + tile.x + tile.width - kBarWidth) / 2;
  renderer.drawRoundedRect(x, slot.y, kBarWidth, slot.height, 1, kBarWidth / 2, false);
  const int fill = std::max(
      kBarWidth,
      static_cast<int>(static_cast<float>(slot.height - 2) * std::clamp(progress / 100.0f, 0.0f, 1.0f) + 0.5f));
  if (progress <= 0.0f) return;
  renderer.fillRoundedRect(x + 1, slot.y + slot.height - 1 - fill, kBarWidth - 2, fill, (kBarWidth - 2) / 2,
                           Color::White);
}

// The cover beside the text, as tall as the tile allows; a two-by-two tile keeps two
// lines under it.
Rect coverRect(const BookOrbitHomeTile& at) {
  return at.size() == Size::S2x2 ? squareHeroCoverRect(at.rect) : heroCoverRect(at.rect);
}

class CurrentBookWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
  void addCovers(const BookOrbitHomeLayout::Grid& grid, const BookOrbitHomeTile& at,
                 BookOrbitHomeStore::CoverPlan& covers) const override;
};

void CurrentBookWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  context.renderer.fillRoundedRect(tile.x, tile.y, tile.width, tile.height, kBookRadius, Color::Black);
  if (!context.model.hasCurrentBook()) {
    const Rect area{tile.x + kPad, tile.y + tile.height / 2 - 28, tile.width - 2 * kPad, 56};
    context.tiles.drawBookTitle(at.columns > 1 ? BOOK_12_FONT_ID : BOOK_10_FONT_ID, area, tr(STR_NO_OPEN_BOOK), 2,
                                false);
    return;
  }
  const RecentBook& book = context.model.data.books->front();
  const Rect cover = coverRect(at);
  switch (at.size()) {
    case Size::S1x1:
      return drawBookCell(context, tile, cover, book);
    case Size::S2x1:
      return drawBookBand(context, tile, cover, book, false);
    case Size::S4x1:
      return drawBookBand(context, tile, cover, book, true);
    case Size::S2x2:
      return drawBookSquare(context, tile, cover, book);
    case Size::S4x2:
      return drawBookFull(context, tile, cover, book);
  }
}

void CurrentBookWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                 BookOrbitHomeStops& stops) const {
  // The current book is what Confirm reopens straight away on the page that shows it first.
  stops.add(at.rect, kBookRadius, kRingOutset, context.model.hasCurrentBook() ? Action::OpenBook : Action::OpenLibrary);
}

void CurrentBookWidget::addCovers(const BookOrbitHomeLayout::Grid&, const BookOrbitHomeTile& at,
                                  BookOrbitHomeStore::CoverPlan& covers) const {
  const Rect cover = coverRect(at);
  covers.add(BookOrbitHomeStore::CoverPlan::List::CurrentBook, 1, cover.width, cover.height);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::currentBook() {
  static constexpr CurrentBookWidget kWidget;
  return kWidget;
}
