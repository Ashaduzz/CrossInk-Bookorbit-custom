#include "BookOrbitHomeTiles.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "BookOrbitHomeLayout.h"
#include "BookOrbitHomeText.h"
#include "BookOrbitHomeTextCheck.h"
#include "RecentBooksStore.h"
#include "components/HomeCoverCache.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/listIcons.h"
#include "fontIds.h"

namespace {
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kMargin;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeLayout::kTitleRowTop;

using BookType::Figure;
using FigureSize = BookType::FigureSize;

constexpr int kNameHeight = 34;     // a tile's name and icon, over its content
constexpr int kBottomPad = 9;       // under the content
constexpr int kCaptionHeight = 21;  // a small line
constexpr int kCaptionGap = 4;      // from a figure's baseline to its caption's line
constexpr int kColumnGap = 14;      // between figures side by side
constexpr int kLeaderPitch = 6;
constexpr int kLeaderGap = 6;
constexpr int kMaxFigures = 8;

EpdFontFamily::Style styleOf(const bool bold) { return bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR; }

bool isBookFont(const int fontId) {
  return fontId == BOOK_10_FONT_ID || fontId == BOOK_12_FONT_ID || fontId == BOOK_14_FONT_ID;
}

FigureSize smaller(const FigureSize size) { return static_cast<FigureSize>(static_cast<int>(size) - 1); }

// The largest size up to largest whose digits are at most height tall.
FigureSize sizeWithin(const int height, FigureSize largest) {
  while (largest != FigureSize::Small && BookType::figureHeight(largest) > height) largest = smaller(largest);
  return largest;
}

// A name starts a ledger's row, so its first letter is a capital, unlike under a figure.
void capitalise(const char* text, char* out, const size_t size) {
  snprintf(out, size, "%s", text);
  if (out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - 'a' + 'A');
}

void report(const Rect& ink, const char* what) {
#ifdef SIMULATOR
  BookOrbitHomeTextCheck::add(ink, what);
#else
  (void)ink;
  (void)what;
#endif
}

// How far in from either end a pill's row starts: the first pixel whose centre falls in the
// end's half circle, counted in half pixels so that odd and even heights both stay exact.
// Two quarter arcs of radius height / 2 share an odd pill's middle row, which then sticks
// out alone as a point.
int pillInset(const int height, const int row) {
  const int dy = 2 * row + 1 - height;
  int inset = 0;
  for (; inset < height / 2; inset++) {
    const int dx = height - 2 * inset - 1;
    if (dx * dx + dy * dy <= height * height) break;
  }
  return inset;
}

void fillPill(const GfxRenderer& renderer, const int x, const int y, const int width, const int height,
              const bool state) {
  for (int row = 0; row < height; row++) {
    const int inset = std::min(pillInset(height, row), width / 2);
    renderer.fillRect(x + inset, y + row, width - 2 * inset, 1, state);
  }
}

// A one-pixel outline: each row of the pill, less the pill one pixel inside it.
void drawPill(const GfxRenderer& renderer, const int x, const int y, const int width, const int height,
              const bool state) {
  for (int row = 0; row < height; row++) {
    const int outer = std::min(pillInset(height, row), width / 2);
    if (row == 0 || row == height - 1) {
      renderer.fillRect(x + outer, y + row, width - 2 * outer, 1, state);
      continue;
    }
    const int inner = 1 + std::min(pillInset(height - 2, row - 1), (width - 2) / 2);
    const int edge = std::max(1, inner - outer);
    renderer.fillRect(x + outer, y + row, edge, 1, state);
    renderer.fillRect(x + width - outer - edge, y + row, edge, 1, state);
  }
}
}  // namespace

std::string BookOrbitHomeTiles::coverPath(const RecentBook& book, const int width, const int height) {
  if (book.coverBmpPath.empty()) return {};
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(width, height);
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, width, height);
}

void BookOrbitHomeTiles::drawTitleRow(const char* title, const int pageCount, const int currentPage,
                                      const int reservedRight) const {
  const int y = kTitleRowTop + UITheme::getTopStatusBarInset(renderer);
  const int titleWidth = renderer.getScreenWidth() - 2 * kMargin - (pageCount * 15 + 8) - reservedRight;
  drawFitted(BookType::titleFont(renderer, BOOK_14_FONT_ID, title), kMargin, y - 3, title, titleWidth, true);
  constexpr int dotRadius = 4;
  int centerX = renderer.getScreenWidth() - kMargin - dotRadius;
  const int centerY = y + 17;
  for (int i = pageCount - 1; i >= 0; i--) {
    drawDot(centerX - dotRadius, centerY - dotRadius, dotRadius, i == currentPage);
    centerX -= 15;
  }
}

void BookOrbitHomeTiles::drawTitleRow(const char* title, const char* counter) const {
  const int y = kTitleRowTop + UITheme::getTopStatusBarInset(renderer);
  const int right = renderer.getScreenWidth() - kMargin;
  const int counterWidth = renderer.getTextWidth(UI_12_FONT_ID, counter);
  drawFitted(BookType::titleFont(renderer, BOOK_14_FONT_ID, title), kMargin, y - 3, title,
             right - counterWidth - 12 - kMargin, true);
  drawRightAligned(UI_12_FONT_ID, right, y, counter, false);
}

// --- A tile ---

void BookOrbitHomeTiles::drawTileFrame(const Rect& tile) const {
  renderer.drawRoundedRect(tile.x, tile.y, tile.width, tile.height, 1, kTileRadius, true);
}

Rect BookOrbitHomeTiles::drawTile(const Rect& tile, const char* name, const freeink::Icon* icon) const {
  drawTileFrame(tile);
  return drawTileName(tile, name, icon);
}

Rect BookOrbitHomeTiles::drawTileName(const Rect& tile, const char* name, const freeink::Icon* icon) const {
  const int reserved = icon != nullptr ? kIconSize + kPad : 0;
  drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 8, name, tile.width - 2 * kPad - reserved);
  if (icon != nullptr) drawIcon(*icon, tile.x + tile.width - kPad - kIconSize + 2, tile.y + 7);
  return Rect{tile.x + kPad, tile.y + kNameHeight, tile.width - 2 * kPad, tile.height - kNameHeight - kBottomPad};
}

Rect BookOrbitHomeTiles::drawTileWith(const Rect& tile, const char* name, const char* detail) const {
  drawTileFrame(tile);
  const int right = tile.x + tile.width - kPad;
  const int baseline = tile.y + 8 + renderer.getFontAscenderSize(SMALL_FONT_ID);
  const Figure figure = BookType::fitFigure(renderer, detail, (tile.width - 2 * kPad) / 2, FigureSize::Small);
  drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 8, name, tile.width - 2 * kPad - figure.width - kPad);
  drawFigureAt(figure, right - figure.width, baseline, true);
  return Rect{tile.x + kPad, tile.y + kNameHeight, tile.width - 2 * kPad, tile.height - kNameHeight - kBottomPad};
}

void BookOrbitHomeTiles::drawCell(const Rect& tile, const freeink::Icon* icon, const char* value,
                                  const char* caption) const {
  drawTileFrame(tile);
  if (icon != nullptr) drawIcon(*icon, tile.x + kPad - 2, tile.y + 9);
  const Rect area{tile.x + kPad, tile.y + kNameHeight, tile.width - 2 * kPad, tile.height - kNameHeight - kBottomPad};
  if (value != nullptr) {
    drawFigure(area, value, caption, FigureSize::Large);
  } else if (caption != nullptr) {
    drawCaption(area, caption);
  }
}

// --- Words ---

void BookOrbitHomeTiles::drawLine(const int fontId, const int x, const int y, const char* text, const bool bold,
                                  const bool black) const {
  const auto style = styleOf(bold);
  renderer.drawText(fontId, x, y, text, black, style);
#ifdef SIMULATOR
  const auto ink = renderer.getTextVerticalBounds(fontId, text, style);
  report(Rect{x, y + ink.top, renderer.getTextWidth(fontId, text, style), ink.bottom - ink.top}, text);
#endif
}

void BookOrbitHomeTiles::drawFitted(const int fontId, const int x, const int y, const char* text, const int maxWidth,
                                    const bool bold, const bool black) const {
  if (maxWidth <= 0) return;
  drawLine(fontId, x, y, renderer.truncatedText(fontId, text, maxWidth, styleOf(bold)).c_str(), bold, black);
}

void BookOrbitHomeTiles::drawRightAligned(const int fontId, const int right, const int y, const char* text,
                                          const bool bold, const bool black) const {
  drawLine(fontId, right - renderer.getTextWidth(fontId, text, styleOf(bold)), y, text, bold, black);
}

void BookOrbitHomeTiles::drawCentered(const int fontId, const int centerX, const int y, const char* text,
                                      const bool bold, const bool black) const {
  drawLine(fontId, centerX - renderer.getTextWidth(fontId, text, styleOf(bold)) / 2, y, text, bold, black);
}

int BookOrbitHomeTiles::drawWrapped(const int fontId, const Rect& area, const char* text, const int maxLines,
                                    const bool bold, const bool black) const {
  // The book face's lines are led for a page of reading; a title's few sit closer.
  const int lineHeight = renderer.getLineHeight(fontId) * (isBookFont(fontId) ? 9 : 10) / 10;
  const int lines = std::min(maxLines, area.height / lineHeight);
  int y = area.y;
  if (lines <= 0 || area.width <= 0) return y;
  for (const std::string& line : renderer.wrappedText(fontId, text, area.width, lines, styleOf(bold))) {
    drawLine(fontId, area.x, y, line.c_str(), bold, black);
    y += lineHeight;
  }
  return y;
}

int BookOrbitHomeTiles::drawBookTitle(const int bookFontId, const Rect& area, const char* title, const int maxLines,
                                      const bool black) const {
  return drawWrapped(BookType::titleFont(renderer, bookFontId, title), area, title, maxLines, true, black);
}

void BookOrbitHomeTiles::drawCaption(const Rect& area, const char* text, const bool black) const {
  drawFitted(SMALL_FONT_ID, area.x, area.y + area.height - kCaptionHeight, text, area.width, false, black);
}

void BookOrbitHomeTiles::drawNote(const Rect& area, const char* text, const freeink::Icon* icon) const {
  const int lineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  constexpr int kTall = 120;
  if (area.height < kTall) {
    drawWrapped(SMALL_FONT_ID, area, text, area.height / lineHeight);
    return;
  }
  const auto lines = renderer.wrappedText(SMALL_FONT_ID, text, area.width, 3);
  const int iconHeight = icon != nullptr ? kIconSize + 10 : 0;
  const int centerX = area.x + area.width / 2;
  int y = area.y + (area.height - iconHeight - static_cast<int>(lines.size()) * lineHeight) / 2 - 8;
  if (icon != nullptr) drawIcon(*icon, centerX - kIconSize / 2, y);
  y += iconHeight;
  for (const std::string& line : lines) {
    drawCentered(SMALL_FONT_ID, centerX, y, line.c_str());
    y += lineHeight;
  }
}

// --- Figures ---

void BookOrbitHomeTiles::drawFigureAt(const Figure& figure, const int x, const int baseline, const bool black) const {
  BookType::drawFigure(renderer, figure.text, x, baseline, figure.size, black);
  const int height = BookType::figureHeight(figure.size);
  report(Rect{x, baseline - height, figure.width, height}, figure.text);
}

int BookOrbitHomeTiles::drawFigure(const Rect& area, const char* value, const char* caption, const FigureSize largest,
                                   const bool black) const {
  const int captionHeight = caption != nullptr ? kCaptionHeight + kCaptionGap : 0;
  const FigureSize size = sizeWithin(area.height - captionHeight, largest);
  const Figure figure = BookType::fitFigure(renderer, value, area.width, size);
  drawFigureAt(figure, area.x, area.y + area.height - (caption != nullptr ? captionHeight : 2), black);
  if (caption != nullptr) drawCaption(area, caption, black);
  return area.x + figure.width;
}

void BookOrbitHomeTiles::drawFigureRow(const Rect& area, const char* const* values, const char* const* captions,
                                       int count, const FigureSize largest) const {
  count = std::min(count, kMaxFigures);
  if (count <= 0) return;
  const int room = area.width - (count - 1) * kColumnGap;
  const int equal = room / count;
  int widths[kMaxFigures];
  FigureSize size = sizeWithin(area.height - kCaptionHeight - kCaptionGap, largest);
  bool even = false;
  while (true) {
    int total = 0;
    int widest = 0;
    for (int i = 0; i < count; i++) {
      widths[i] =
          std::max(BookType::figureWidth(renderer, values[i], size), renderer.getTextWidth(SMALL_FONT_ID, captions[i]));
      total += widths[i];
      widest = std::max(widest, widths[i]);
    }
    even = widest <= equal;
    // Columns of one width, or of their own widths with what is left shared between them.
    if (!even && total <= room) {
      for (int i = 0; i < count; i++) widths[i] += (room - total) / count;
      break;
    }
    if (even) break;
    if (size == FigureSize::Small) {
      even = true;
      break;
    }
    size = smaller(size);
  }
  int x = area.x;
  for (int i = 0; i < count; i++) {
    const int width = even ? equal : widths[i];
    drawFigure(Rect{x, area.y, width, area.height}, values[i], captions[i], size);
    x += width + kColumnGap;
  }
}

void BookOrbitHomeTiles::drawLeader(const int left, const int right, const int baseline) const {
  // On one grid for the whole screen, so that the dots of a list stand in columns.
  for (int x = (left + kLeaderGap + kLeaderPitch - 1) / kLeaderPitch * kLeaderPitch; x + 2 <= right - kLeaderGap;
       x += kLeaderPitch) {
    renderer.fillRect(x, baseline - 2, 2, 2);
  }
}

void BookOrbitHomeTiles::drawLedger(const Rect& area, const char* const* names, const char* const* values,
                                    int count) const {
  constexpr int kMinPitch = 25;
  constexpr int kMaxPitch = 36;
  constexpr int kMinLeader = 14;
  count = std::min({count, kMaxFigures, area.height / kMinPitch});
  if (count <= 0) return;
  const int pitch = std::min(kMaxPitch, area.height / count);
  Figure figures[kMaxFigures];
  char name[32];
  bool large = true;
  for (int i = 0; i < count; i++) {
    figures[i] = BookType::fitFigure(renderer, values[i], area.width * 3 / 5, FigureSize::Small);
    capitalise(names[i], name, sizeof(name));
    large = large && renderer.getTextWidth(UI_10_FONT_ID, name) <= area.width - figures[i].width - kMinLeader;
  }
  const int font = large ? UI_10_FONT_ID : SMALL_FONT_ID;
  const int right = area.x + area.width;
  for (int i = 0; i < count; i++) {
    const int baseline = area.y + i * pitch + (pitch + BookType::figureHeight(FigureSize::Small)) / 2;
    capitalise(names[i], name, sizeof(name));
    const std::string shown = renderer.truncatedText(font, name, area.width - figures[i].width - kMinLeader);
    drawLine(font, area.x, baseline - renderer.getFontAscenderSize(font), shown.c_str(), false, true);
    drawFigureAt(figures[i], right - figures[i].width, baseline, true);
    drawLeader(area.x + renderer.getTextWidth(font, shown.c_str()), right - figures[i].width, baseline);
  }
}

namespace {
// A row's title: on one line where lastWidth has room for it, otherwise over two when it may,
// the first of them as long as the row since only the last stands beside the figure.
std::vector<std::string> titleLines(const GfxRenderer& renderer, const int font, const char* title, const int fullWidth,
                                    const int lastWidth, const bool twoLines) {
  constexpr auto kBold = EpdFontFamily::BOLD;
  if (!twoLines || renderer.getTextWidth(font, title, kBold) <= lastWidth) {
    return {renderer.truncatedText(font, title, lastWidth, kBold)};
  }
  const std::string text = title;
  for (size_t space = text.rfind(' '); space != std::string::npos && space > 0; space = text.rfind(' ', space - 1)) {
    const std::string last = text.substr(space + 1);
    if (renderer.getTextWidth(font, last.c_str(), kBold) > lastWidth) break;
    const std::string first = text.substr(0, space);
    if (renderer.getTextWidth(font, first.c_str(), kBold) <= fullWidth) return {first, last};
  }
  return renderer.wrappedText(font, title, lastWidth, 2, kBold);
}
}  // namespace

void BookOrbitHomeTiles::drawBookLine(const Rect& row, const char* title, const char* value) const {
  constexpr int kMinLeader = 14;
  // Under 24 a figure on the second line would touch the first line's descenders.
  constexpr int kMinLinePitch = 24;
  constexpr int kMaxLinePitch = 25;
  const int linePitch = std::min(kMaxLinePitch, std::max(kMinLinePitch, row.height / 2));
  const int font = BookType::titleFont(renderer, BOOK_10_FONT_ID, title);
  const int right = row.x + row.width;
  Figure figure;
  int width = row.width;
  if (value != nullptr) {
    figure = BookType::fitFigure(renderer, value, row.width / 2, FigureSize::Small);
    width -= figure.width + kMinLeader;
  }
  const auto lines = titleLines(renderer, font, title, row.width, width, row.height >= 2 * kMinLinePitch);
  if (lines.empty()) return;
  // The figure stands on the last line, at the end of its leader.
  const int below = static_cast<int>(lines.size() - 1) * linePitch;
  const int first = row.y + (row.height + BookType::figureHeight(FigureSize::Small) - below) / 2;
  int baseline = first;
  for (const std::string& line : lines) {
    drawLine(font, row.x, baseline - renderer.getFontAscenderSize(font), line.c_str(), true, true);
    baseline += linePitch;
  }
  if (value == nullptr) return;
  baseline -= linePitch;
  drawFigureAt(figure, right - figure.width, baseline, true);
  const std::string& last = lines.back();
  const bool cut = last.size() >= 3 && (last.compare(last.size() - 3, 3, "...") == 0 ||
                                        last.compare(last.size() - 3, 3, "\xE2\x80\xA6") == 0);
  if (!cut) {
    drawLeader(row.x + renderer.getTextWidth(font, last.c_str(), EpdFontFamily::BOLD), right - figure.width, baseline);
  }
}

// --- Marks ---

void BookOrbitHomeTiles::drawIcon(const freeink::Icon& icon, const int x, const int y) const {
  drawLucideIcon(renderer, icon, x, y);
  // Its strokes start two pixels in.
  report(Rect{x + 2, y + 2, kIconSize - 4, kIconSize - 4}, "icon");
}

void BookOrbitHomeTiles::drawStatsIcon(const uint8_t* icon, const int x, const int y) const {
  renderer.drawIcon(icon, x, y, kIconSize, kIconSize);
  report(Rect{x + 2, y + 2, kIconSize - 4, kIconSize - 4}, "icon");
}

void BookOrbitHomeTiles::drawDot(const int left, const int top, const int radius, const bool filled) const {
  const int size = 2 * radius + 1;
  if (filled) {
    renderer.fillRoundedRect(left, top, size, size, radius, Color::Black);
  } else {
    renderer.drawRoundedRect(left, top, size, size, 1, radius, true);
  }
}

void BookOrbitHomeTiles::drawBar(const int x, const int base, const int width, const int chartHeight,
                                 const uint32_t value, const uint32_t highest, const bool emphasized) const {
  const int height = std::max(value > 0 ? 3 : 1, static_cast<int>(chartHeight * value / highest));
  if (emphasized) {
    renderer.fillRect(x, base - height, width, height);
  } else {
    renderer.fillRectDither(x, base - height, width, height, Color::DarkGray);
    renderer.drawRect(x, base - height, width, height);
  }
}

void BookOrbitHomeTiles::drawProgressBar(const int x, const int y, const int width, const int height,
                                         const float fraction, const bool black) const {
  drawPill(renderer, x, y, width, height, black);
  const float clamped = std::clamp(fraction, 0.0f, 1.0f);
  if (clamped <= 0.0f) return;
  const int fill = std::max(height, static_cast<int>(static_cast<float>(width - 2) * clamped + 0.5f));
  fillPill(renderer, x + 1, y + 1, std::min(fill, width - 2), height - 2, black);
}

void BookOrbitHomeTiles::drawColumnChart(const Rect& area, const uint32_t* values, const int count,
                                         const int emphasized, const char* initials, const int maxBarWidth,
                                         const bool labelValues) const {
  const int barWidth = std::min(maxBarWidth, (area.width - (count - 1) * 6) / count);
  const int gap = count > 1 ? (area.width - count * barWidth) / (count - 1) : 0;
  const int labelHeight = initials != nullptr ? 21 : 0;
  char value[12];
  // Every value over its bar, or none: "1397" would run into its neighbour in a narrow tile.
  bool labelled = labelValues;
  for (int i = 0; labelled && i < count; i++) {
    snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(values[i]));
    labelled = renderer.getTextWidth(SMALL_FONT_ID, value) <= barWidth + gap - 2;
  }
  const int valueHeight = labelled ? 21 : 0;
  const int base = area.y + area.height - labelHeight;
  const int chartHeight = base - area.y - valueHeight;
  uint32_t highest = 1;
  for (int i = 0; i < count; i++) highest = std::max(highest, values[i]);
  for (int i = 0; i < count; i++) {
    const int x = area.x + i * (barWidth + gap);
    drawBar(x, base, barWidth, chartHeight, values[i], highest, i == emphasized);
    if (labelled && values[i] > 0) {
      snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(values[i]));
      const int top = base - std::max(3, static_cast<int>(chartHeight * values[i] / highest)) - valueHeight;
      drawCentered(SMALL_FONT_ID, x + barWidth / 2, top, value);
    }
    if (initials == nullptr) continue;
    char initial[5];
    BookOrbitHomeText::copyInitial(initials, i, initial, sizeof(initial));
    drawCentered(SMALL_FONT_ID, x + barWidth / 2, base, initial);
  }
  renderer.drawLine(area.x, base, area.x + area.width - 1, base);
}

void BookOrbitHomeTiles::drawCover(const RecentBook& book, const Rect& slot, const bool onBlack) const {
  drawCoverFile(coverPath(book, slot.width, slot.height).c_str(), slot, onBlack);
}

void BookOrbitHomeTiles::drawCoverFile(const char* path, const Rect& slot, const bool onBlack) const {
  report(slot, "cover");
  // A cover already painted this Home visit comes back from PSRAM, with no SD read.
  const uint32_t key = path[0] != '\0' && coverCache ? KeyedCoverCache::keyFor(path, onBlack) : 0;
  const auto uiRect = [](const Rect& r) {
    return freeink::ui::Rect{static_cast<int16_t>(r.x), static_cast<int16_t>(r.y), static_cast<int16_t>(r.width),
                             static_cast<int16_t>(r.height)};
  };
  const freeink::ui::Rect cacheSlot = uiRect(slot);
  if (key != 0 && coverCache->restore(key, cacheSlot)) return;
  if (path[0] != '\0' && Storage.exists(path)) {
    HalFile file;
    if (Storage.openFileForRead("HOME", path, file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok) {
        const Rect fitted = fittedBitmapRect(bitmap, slot);
        renderer.fillRect(fitted.x, fitted.y, fitted.width, fitted.height, false);
        renderer.drawBitmap(bitmap, fitted.x, fitted.y, fitted.width, fitted.height);
        renderer.drawRect(fitted.x, fitted.y, fitted.width, fitted.height, !onBlack);
        file.close();
        if (key != 0) coverCache->store(key, cacheSlot, uiRect(fitted));
        return;
      }
      file.close();
    }
  }
  renderer.fillRect(slot.x, slot.y, slot.width, slot.height, false);
  renderer.drawRect(slot.x, slot.y, slot.width, slot.height, !onBlack);
  if (slot.width >= icon_book_open_32.w + 8) {
    drawLucideIcon(renderer, icon_book_open_32, slot.x + (slot.width - icon_book_open_32.w) / 2,
                   slot.y + (slot.height - icon_book_open_32.h) / 2);
  }
}
