#pragma once

#include "BookOrbitHomePagesStore.h"

class BookOrbitHomeWidget;

namespace BookOrbitHomeWidgets {

// The widget a page's slot names; null for an empty slot.
const BookOrbitHomeWidget* find(BookOrbitHomePages::Widget widget);

// Each widget's instance, defined in its own file.
// reading/: the books being read and what comes from reading them.
const BookOrbitHomeWidget& currentBook();
const BookOrbitHomeWidget& alsoReading();
const BookOrbitHomeWidget& forecast();
const BookOrbitHomeWidget& highlight();
// stats/: reading habits and records.
const BookOrbitHomeWidget& streak();
const BookOrbitHomeWidget& week();
const BookOrbitHomeWidget& goal();
const BookOrbitHomeWidget& year();
const BookOrbitHomeWidget& timeOfDay();
const BookOrbitHomeWidget& weekdays();
const BookOrbitHomeWidget& records();
const BookOrbitHomeWidget& activity();
const BookOrbitHomeWidget& badge();
const BookOrbitHomeWidget& thisMonth();
const BookOrbitHomeWidget& readingSpeed();
const BookOrbitHomeWidget& finishedThisYear();
const BookOrbitHomeWidget& mostRead();
// ratings/: the stars given to the books on the card.
const BookOrbitHomeWidget& rateThese();
const BookOrbitHomeWidget& favourites();
const BookOrbitHomeWidget& ratingsSummary();
// library/: the server's books, what the card holds, and the sync that links them.
const BookOrbitHomeWidget& shelf();
const BookOrbitHomeWidget& catalog();
const BookOrbitHomeWidget& authors();
const BookOrbitHomeWidget& series();
const BookOrbitHomeWidget& card();
const BookOrbitHomeWidget& bookOrbit();
const BookOrbitHomeWidget& downloads();
const BookOrbitHomeWidget& pickForMe();
const BookOrbitHomeWidget& gatheringDust();
const BookOrbitHomeWidget& toReadPile();
const BookOrbitHomeWidget& seriesProgress();
// device/: the day, the reader itself and quick ways around it.
const BookOrbitHomeWidget& today();
const BookOrbitHomeWidget& battery();
const BookOrbitHomeWidget& updateReady();
const BookOrbitHomeWidget& shortcuts();
const BookOrbitHomeWidget& batteryUse();
// book/: what the current book holds besides its page.
const BookOrbitHomeWidget& peekPage();
const BookOrbitHomeWidget& dogEars();
const BookOrbitHomeWidget& wordsLookedUp();
const BookOrbitHomeWidget& bookStats();
const BookOrbitHomeWidget& nextInSeries();

}  // namespace BookOrbitHomeWidgets
