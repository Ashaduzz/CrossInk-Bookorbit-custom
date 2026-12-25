#pragma once

#include <cstdint>
#include <string>

#include "components/BookType.h"

class GfxRenderer;
class KeyedCoverCache;
struct RecentBook;
struct Rect;
namespace freeink {
struct Icon;
}

// The drawing the BookOrbit Home's pages share. Every tile is built from these parts: its name
// in small type with its icon, then book titles and figures in the book face, and rows whose
// dotted leaders run to their figures as in a table of contents. Each part draws inside the
// rect it is given, whatever the length of what it shows: a figure steps down in size, words
// wrap or end in an ellipsis.
class BookOrbitHomeTiles {
 public:
  using FigureSize = BookType::FigureSize;

  explicit BookOrbitHomeTiles(GfxRenderer& renderer, KeyedCoverCache* coverCache = nullptr)
      : renderer(renderer), coverCache(coverCache) {}

  // Empty when the book has no cover file to draw.
  static std::string coverPath(const RecentBook& book, int width, int height);

  // The page's title, then a dot per page with the current one filled. reservedRight
  // keeps that much room free left of the dots (the Home page's Search button).
  void drawTitleRow(const char* title, int pageCount, int currentPage, int reservedRight = 0) const;
  // The same row with a counter at the right, such as "2 / 11", in place of the dots.
  void drawTitleRow(const char* title, const char* counter) const;

  // --- A tile ---
  void drawTileFrame(const Rect& tile) const;
  // The frame, the tile's name and its icon. Returns the room under them.
  Rect drawTile(const Rect& tile, const char* name, const freeink::Icon* icon = nullptr) const;
  // The same with a figure or a few words at the right in place of the icon.
  Rect drawTileWith(const Rect& tile, const char* name, const char* detail) const;
  // The name and icon alone, for a part of a tile. Returns the room under them.
  Rect drawTileName(const Rect& tile, const char* name, const freeink::Icon* icon) const;
  // A one-cell tile: an icon, a figure and what it counts. A null icon leaves its corner to
  // the caller; a null figure leaves its room empty.
  void drawCell(const Rect& tile, const freeink::Icon* icon, const char* value, const char* caption) const;

  // --- Words ---
  // One line in font, cut with an ellipsis at maxWidth.
  void drawFitted(int fontId, int x, int y, const char* text, int maxWidth, bool bold = false, bool black = true) const;
  void drawRightAligned(int fontId, int right, int y, const char* text, bool bold = false, bool black = true) const;
  void drawCentered(int fontId, int centerX, int y, const char* text, bool bold = false, bool black = true) const;
  // Up to maxLines lines, as many as the area is tall for. Returns the y under the last one.
  int drawWrapped(int fontId, const Rect& area, const char* text, int maxLines, bool bold = false,
                  bool black = true) const;
  // A book's title in the book face (BOOK_10, _12 or _14), wrapped the same way.
  int drawBookTitle(int bookFontId, const Rect& area, const char* title, int maxLines, bool black = true) const;
  // A small line along the area's bottom: what a figure counts, where a highlight is from.
  void drawCaption(const Rect& area, const char* text, bool black = true) const;
  // Why a tile has nothing to show: centred under its icon in a tall one.
  void drawNote(const Rect& area, const char* text, const freeink::Icon* icon = nullptr) const;

  // --- Figures ---
  // A figure over its caption, both at the area's bottom left. Returns the x after the figure.
  int drawFigure(const Rect& area, const char* value, const char* caption, FigureSize largest, bool black = true) const;
  // Figures over their captions side by side, all of one size.
  void drawFigureRow(const Rect& area, const char* const* values, const char* const* captions, int count,
                     FigureSize largest) const;
  // A row per figure: its name, a dotted leader, and the figure at the right.
  void drawLedger(const Rect& area, const char* const* names, const char* const* values, int count) const;
  // One such row for a book. value may be null; the row is as tall as rect.
  void drawBookLine(const Rect& row, const char* title, const char* value) const;
  // The dots between two x on a line's baseline.
  void drawLeader(int left, int right, int baseline) const;

  // --- Marks ---
  void drawIcon(const freeink::Icon& icon, int x, int y) const;
  // The reading stats' own 24 px icons.
  void drawStatsIcon(const uint8_t* icon, int x, int y) const;
  void drawDot(int left, int top, int radius, bool filled) const;
  void drawBar(int x, int base, int width, int chartHeight, uint32_t value, uint32_t highest, bool emphasized) const;
  void drawProgressBar(int x, int y, int width, int height, float fraction, bool black = true) const;
  // Bars over their initials, or bare bars when initials is null; labelValues writes each
  // value over its bar where all of them have the room.
  void drawColumnChart(const Rect& area, const uint32_t* values, int count, int emphasized, const char* initials,
                       int maxBarWidth = 22, bool labelValues = false) const;
  void drawCover(const RecentBook& book, const Rect& slot, bool onBlack) const;
  void drawCoverFile(const char* path, const Rect& slot, bool onBlack) const;

 private:
  void drawLine(int fontId, int x, int y, const char* text, bool bold, bool black) const;
  void drawFigureAt(const BookType::Figure& figure, int x, int baseline, bool black) const;

  GfxRenderer& renderer;
  KeyedCoverCache* coverCache;  // PSRAM copies of painted covers; null draws from the card
};
