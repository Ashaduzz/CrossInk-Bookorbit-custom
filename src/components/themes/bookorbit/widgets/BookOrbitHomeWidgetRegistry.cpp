#include "BookOrbitHomeWidgetRegistry.h"

namespace BookOrbitHomeWidgets {

const BookOrbitHomeWidget* find(const BookOrbitHomePages::Widget widget) {
  using Widget = BookOrbitHomePages::Widget;
  switch (widget) {
    case Widget::None:
    case Widget::Count:
      break;
    case Widget::CurrentBook:
      return &currentBook();
    case Widget::AlsoReading:
      return &alsoReading();
    case Widget::Streak:
      return &streak();
    case Widget::Week:
      return &week();
    case Widget::Goal:
      return &goal();
    case Widget::Forecast:
      return &forecast();
    case Widget::Year:
      return &year();
    case Widget::TimeOfDay:
      return &timeOfDay();
    case Widget::Weekdays:
      return &weekdays();
    case Widget::Records:
      return &records();
    case Widget::Activity:
      return &activity();
    case Widget::Highlight:
      return &highlight();
    case Widget::Badge:
      return &badge();
    case Widget::Shelf:
      return &shelf();
    case Widget::Catalog:
      return &catalog();
    case Widget::Authors:
      return &authors();
    case Widget::Series:
      return &series();
    case Widget::Card:
      return &card();
    case Widget::BookOrbit:
      return &bookOrbit();
    case Widget::Today:
      return &today();
    case Widget::Battery:
      return &battery();
    case Widget::UpdateReady:
      return &updateReady();
    case Widget::Shortcuts:
      return &shortcuts();
    case Widget::BatteryUse:
      return &batteryUse();
    case Widget::PeekPage:
      return &peekPage();
    case Widget::DogEars:
      return &dogEars();
    case Widget::WordsLookedUp:
      return &wordsLookedUp();
    case Widget::BookStats:
      return &bookStats();
    case Widget::NextInSeries:
      return &nextInSeries();
    case Widget::ThisMonth:
      return &thisMonth();
    case Widget::ReadingSpeed:
      return &readingSpeed();
    case Widget::FinishedThisYear:
      return &finishedThisYear();
    case Widget::MostRead:
      return &mostRead();
    case Widget::RateThese:
      return &rateThese();
    case Widget::Favourites:
      return &favourites();
    case Widget::RatingsSummary:
      return &ratingsSummary();
    case Widget::Downloads:
      return &downloads();
    case Widget::PickForMe:
      return &pickForMe();
    case Widget::GatheringDust:
      return &gatheringDust();
    case Widget::ToReadPile:
      return &toReadPile();
    case Widget::SeriesProgress:
      return &seriesProgress();
  }
  return nullptr;
}

}  // namespace BookOrbitHomeWidgets
