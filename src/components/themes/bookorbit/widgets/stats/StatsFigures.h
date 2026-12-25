#pragma once

#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"

class BookOrbitHomeModel;
namespace freeink {
struct Icon;
}

// The figures the Records and Activity widgets share: values over their labels, more of
// them as the tile grows.
namespace BookOrbitHomeStatsFigures {

// Up to eight figures with their labels, laid out by drawFigures(), the most telling first.
struct Figures {
  static constexpr int kMax = 8;
  char text[kMax][16] = {};
  const char* labels[kMax] = {};
  const char* values[kMax] = {};
  int count = 0;
  // In two cells, the first figure over these words rather than beside the second one.
  char note[32] = "";

  // A figure left "-" is one not known yet: drawFigures() leaves it out.
  char* add(const char* label) {
    labels[count] = label;
    values[count] = text[count];
    return text[count++];
  }
};

void addRecords(const BookOrbitHomeModel& model, Figures& figures);
void addActivity(const BookOrbitHomeModel& model, Figures& figures);

// A tile of figures under its name: one in a cell, two side by side, four across a band. A
// square sets the first one large over a list of the rest, and a full tile beside it, or
// eight of them in two rows.
void drawFigures(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const char* name,
                 const freeink::Icon* icon, const Figures& figures);

}  // namespace BookOrbitHomeStatsFigures
