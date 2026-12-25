#include "BookType.h"

#include <GfxRenderer.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "fontIds.h"

namespace BookType {
namespace {

struct SizeSpec {
  int digitFont;
  int unitFont;
  EpdFontFamily::Style unitStyle;
  uint8_t height;   // the digits, over the baseline
  uint8_t tight;    // between a digit and the unit written against it: "45h"
  uint8_t word;     // between a digit and a word: "5 Jan"
  uint8_t between;  // between a unit and the next digit: "45h 58m"
};

constexpr SizeSpec kSizes[] = {
    {NUMBER_12_FONT_ID, SMALL_FONT_ID, EpdFontFamily::REGULAR, 18, 1, 4, 5},
    {NUMBER_16_FONT_ID, UI_10_FONT_ID, EpdFontFamily::REGULAR, 24, 2, 5, 6},
    {NUMBER_20_FONT_ID, UI_10_FONT_ID, EpdFontFamily::BOLD, 30, 2, 6, 8},
    {NUMBER_26_FONT_ID, UI_12_FONT_ID, EpdFontFamily::BOLD, 39, 3, 7, 10},
    {NUMBER_34_FONT_ID, UI_12_FONT_ID, EpdFontFamily::BOLD, 51, 4, 9, 12},
};

const SizeSpec& specOf(const FigureSize size) { return kSizes[static_cast<size_t>(size)]; }

// A figure cut into runs of digits and of everything else.
class Runs {
 public:
  explicit Runs(const char* value) : at(value) {}

  char text[24] = "";
  bool digits = false;
  bool spaced = false;  // a space came before the run

  bool next() {
    spaced = false;
    while (*at == ' ') {
      spaced = true;
      fraction = false;
      at++;
    }
    if (*at == '\0') return false;
    digits = isDigit(*at);
    size_t length = 0;
    while (*at != '\0' && *at != ' ' && isDigit(*at) == digits) {
      // "23/52": the total is as small as a unit.
      if (*at == '/') fraction = true;
      if (length + 1 < sizeof(text)) text[length++] = *at;
      at++;
    }
    text[length] = '\0';
    return true;
  }

 private:
  bool isDigit(const char c) const { return !fraction && c >= '+' && c <= ':' && c != '/'; }

  const char* at;
  bool fraction = false;
};

// Walks a figure's runs from x on; draws them when asked to. Returns the x after the last one.
int layRuns(const GfxRenderer& renderer, const char* value, int x, const int baseline, const FigureSize size,
            const bool draw, const bool black) {
  const SizeSpec& spec = specOf(size);
  Runs runs(value);
  bool first = true;
  bool digitsBefore = false;
  while (runs.next()) {
    if (!first) {
      const bool wordAfterDigits = digitsBefore && !runs.digits;
      x += !runs.spaced ? spec.tight : wordAfterDigits ? spec.word : spec.between;
    }
    const int font = runs.digits ? spec.digitFont : spec.unitFont;
    const auto style = runs.digits ? EpdFontFamily::REGULAR : spec.unitStyle;
    if (draw) renderer.drawText(font, x, baseline - renderer.getFontAscenderSize(font), runs.text, black, style);
    x += renderer.getTextWidth(font, runs.text, style);
    digitsBefore = runs.digits;
    first = false;
  }
  return x;
}

// Leaves out the figure's least telling part. False when there is nothing to leave out.
bool shorten(char* text, const size_t size) {
  // The minutes after the hours, or the word after the number.
  char* space = strrchr(text, ' ');
  if (space != nullptr && space != text) {
    *space = '\0';
    return true;
  }
  char* end = nullptr;
  const unsigned long number = strtoul(text, &end, 10);
  if (end == text || *end != '\0' || number < 10000) return false;
  if (number < 100000) {
    snprintf(text, size, "%lu.%luk", number / 1000, number % 1000 / 100);
  } else {
    snprintf(text, size, "%luk", number / 1000);
  }
  return true;
}

}  // namespace

int titleFont(const GfxRenderer& renderer, const int bookFontId, const char* text) {
  const auto& fonts = renderer.getFontMap();
  const auto font = fonts.find(bookFontId);
  bool covered = font != fonts.end();
  auto at = reinterpret_cast<const unsigned char*>(text);
  while (covered && *at != '\0') covered = font->second.hasCodepoint(utf8NextCodepoint(&at), EpdFontFamily::BOLD);
  if (covered) return bookFontId;
  return bookFontId == BOOK_10_FONT_ID ? UI_10_FONT_ID : UI_12_FONT_ID;
}

int headerFont(const GfxRenderer& renderer, const char* title, const bool filenameTitle) {
  const int font = titleFont(renderer, BOOK_14_FONT_ID, title);
  return filenameTitle && font != BOOK_14_FONT_ID ? renderer.filenameFontId(UI_12_FONT_ID) : font;
}

int figureHeight(const FigureSize size) { return specOf(size).height; }

int figureWidth(const GfxRenderer& renderer, const char* value, const FigureSize size) {
  return layRuns(renderer, value, 0, 0, size, false, true);
}

void drawFigure(const GfxRenderer& renderer, const char* value, const int x, const int baseline, const FigureSize size,
                const bool black) {
  layRuns(renderer, value, x, baseline, size, true, black);
}

Figure fitFigure(const GfxRenderer& renderer, const char* value, const int maxWidth, const FigureSize largest) {
  Figure figure;
  snprintf(figure.text, sizeof(figure.text), "%s", value);
  do {
    for (int size = static_cast<int>(largest); size >= 0; size--) {
      figure.size = static_cast<FigureSize>(size);
      figure.width = figureWidth(renderer, figure.text, figure.size);
      if (figure.width <= maxWidth) return figure;
    }
  } while (shorten(figure.text, sizeof(figure.text)));
  return figure;
}

}  // namespace BookType
