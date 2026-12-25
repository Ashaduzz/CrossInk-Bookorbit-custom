#pragma once

#include <cstddef>
#include <cstdint>

class GfxRenderer;

// The interface's book face, Bitter: titles set as on a book's spine, and figures whose digits
// are large with their units small beside them ("45h 58m", "5 Jan", "23/52"). Labels and
// everything the face has no letters for stay in the UI font.
namespace BookType {

// bookFontId (BOOK_10, _12 or _14) when it has every letter of text, otherwise the UI font of
// about its size, which the reader's language fonts extend to other scripts.
int titleFont(const GfxRenderer& renderer, int bookFontId, const char* text);

// The font of a screen's title: the book face, else the UI font, or for a title that comes from
// a file or a book the font that has its script.
int headerFont(const GfxRenderer& renderer, const char* title, bool filenameTitle = false);

// Digits of 12, 16, 20, 26 and 34 points: 19 to 52 pixels tall.
enum class FigureSize : uint8_t { Small, Medium, Large, Huge, Giant };

// The height of a figure's digits, all of it over the baseline.
int figureHeight(FigureSize size);
int figureWidth(const GfxRenderer& renderer, const char* value, FigureSize size);
void drawFigure(const GfxRenderer& renderer, const char* value, int x, int baseline, FigureSize size,
                bool black = true);

// A figure cut to a width: its text and the size that text fits at.
struct Figure {
  char text[24] = "";
  FigureSize size = FigureSize::Small;
  int width = 0;
};

// The largest size up to largest at which value is at most maxWidth wide. A value too wide even
// when small loses its least telling part: the minutes of "245h 58m", the last digits of
// "284310" ("284k").
Figure fitFigure(const GfxRenderer& renderer, const char* value, int maxWidth, FigureSize largest);

}  // namespace BookType
