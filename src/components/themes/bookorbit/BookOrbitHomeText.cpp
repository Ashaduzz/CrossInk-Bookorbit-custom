#include "BookOrbitHomeText.h"

#include <I18n.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "RecentBooksStore.h"

namespace BookOrbitHomeText {

void copyInitial(const char* initials, const int index, char* out, const size_t outSize) {
  const auto* cursor = reinterpret_cast<const unsigned char*>(initials);
  for (int i = 0; i < index; i++) utf8NextCodepoint(&cursor);
  const auto* start = cursor;
  utf8NextCodepoint(&cursor);
  const size_t length = std::min(static_cast<size_t>(cursor - start), outSize - 1);
  memcpy(out, start, length);
  out[length] = '\0';
}

void copyToken(const char* list, int index, char* out, const size_t outSize) {
  while (index > 0 && *list != '\0') {
    if (*list++ == ',') index--;
  }
  size_t length = 0;
  while (list[length] != '\0' && list[length] != ',' && length + 1 < outSize) {
    out[length] = list[length];
    length++;
  }
  out[length] = '\0';
}

void formatHours(const uint32_t hours, char* out, const size_t outSize) {
  snprintf(out, outSize, "%luh", static_cast<unsigned long>(hours));
}

void formatCount(const uint32_t value, char* out, const size_t outSize) {
  snprintf(out, outSize, "%lu", static_cast<unsigned long>(value));
}

void formatPercent(const float percent, char* out, const size_t outSize) {
  snprintf(out, outSize, "%d%%", static_cast<int>(percent + 0.5f));
}

const char* bookTitle(const RecentBook& book) { return book.title.empty() ? book.path.c_str() : book.title.c_str(); }

void copyLastSevenInitials(const int todayOfWeek, char* out, const size_t outSize) {
  const char* initials = tr(STR_HOME_WEEKDAY_INITIALS);
  size_t used = 0;
  for (int i = 0; i < 7; i++) {
    char initial[5];
    copyInitial(initials, (todayOfWeek + 1 + i) % 7, initial, sizeof(initial));
    const size_t length = strlen(initial);
    if (used + length >= outSize) break;
    memcpy(out + used, initial, length);
    used += length;
  }
  out[used] = '\0';
}

StrId shelfKindName(const BookOrbitHomeShelfKind kind) {
  switch (kind) {
    case BookOrbitHomeShelfKind::DISCOVER:
      break;
    case BookOrbitHomeShelfKind::RECENTLY_ADDED:
      return StrId::STR_HOME_RECENTLY_ADDED;
    case BookOrbitHomeShelfKind::NEW_ON_READER:
      return StrId::STR_HOME_NEW_ON_READER;
    case BookOrbitHomeShelfKind::WANT_TO_READ:
      return StrId::STR_BOOKORBIT_WANT_TO_READ;
    case BookOrbitHomeShelfKind::COLLECTION:
      return StrId::STR_HOME_COLLECTION;
    case BookOrbitHomeShelfKind::SMART_SCOPE:
      return StrId::STR_HOME_SMART_SCOPE;
  }
  return StrId::STR_HOME_DISCOVER;
}

const char* shelfTitle(const BookOrbitHomeShelfSource& source) {
  // The server names every collection and SmartScope; its id stands in for a name lost.
  if (isNamedHomeShelfKind(source.kind)) return source.name[0] != '\0' ? source.name : source.id;
  return I18N.get(shelfKindName(source.kind));
}

StrId layoutName(const BookOrbitHomePages::Layout layout) {
  using Layout = BookOrbitHomePages::Layout;
  switch (layout) {
    case Layout::Home:
      return StrId::STR_HOME;
    case Layout::Library:
      return StrId::STR_LIBRARY;
    case Layout::Stats:
      return StrId::STR_HOME_STATS;
    case Layout::Reading:
      return StrId::STR_HOME_READING;
    case Layout::StatsWide:
      return StrId::STR_HOME_LAYOUT_STATS_WIDE;
    case Layout::Mosaic:
      return StrId::STR_HOME_LAYOUT_MOSAIC;
    case Layout::Dashboard:
      return StrId::STR_HOME_LAYOUT_DASHBOARD;
    case Layout::Magazine:
      return StrId::STR_HOME_LAYOUT_MAGAZINE;
    case Layout::Columns:
      return StrId::STR_HOME_LAYOUT_COLUMNS;
    case Layout::Bands:
      return StrId::STR_HOME_LAYOUT_BANDS;
    case Layout::NowReading:
      return StrId::STR_HOME_LAYOUT_NOW_READING;
    case Layout::BookOrbit:
      return StrId::STR_BOOKORBIT;
    case Layout::MyYear:
      return StrId::STR_HOME_MY_YEAR;
    case Layout::MyBooks:
      return StrId::STR_HOME_MY_BOOKS;
    case Layout::Compact:
    case Layout::Count:
      break;
  }
  return StrId::STR_HOME_LAYOUT_COMPACT;
}

StrId templateName(const BookOrbitHomePages::Template origin) {
  using BookOrbitHomePages::Template;
  switch (origin) {
    case Template::Home:
      return StrId::STR_HOME;
    case Template::Library:
      return StrId::STR_LIBRARY;
    case Template::Stats:
      return StrId::STR_HOME_STATS;
    case Template::BookOrbit:
      return StrId::STR_BOOKORBIT;
    case Template::MyYear:
      return StrId::STR_HOME_MY_YEAR;
    case Template::MyBooks:
      return StrId::STR_HOME_MY_BOOKS;
    case Template::Empty:
    case Template::Count:
      break;
  }
  return StrId::STR_HOME_EMPTY_PAGE;
}

void formatPageName(const BookOrbitHomePages::Config& config, const int page, char* out, const size_t outSize) {
  using BookOrbitHomePages::Template;
  if (page <= 0 || page >= config.pageCount) {
    snprintf(out, outSize, "%s", tr(STR_HOME));
    return;
  }
  const BookOrbitHomePages::PageEntry& entry = config.pages[page];
  if (entry.name[0] != '\0') {
    snprintf(out, outSize, "%s", entry.name);
  } else if (entry.origin != Template::Empty && entry.origin < Template::Count) {
    snprintf(out, outSize, "%s", I18N.get(templateName(entry.origin)));
  } else {
    snprintf(out, outSize, tr(STR_HOME_PAGE_NUMBER_FORMAT), page + 1);
  }
}

void formatLayoutName(const BookOrbitHomePages::Config& config, const BookOrbitHomePages::Layout layout, char* out,
                      const size_t outSize) {
  const int custom = BookOrbitHomePages::customLayoutIndex(layout);
  if (custom < 0) {
    snprintf(out, outSize, "%s", I18N.get(layoutName(layout)));
  } else if (config.layouts[custom].name[0] != '\0') {
    snprintf(out, outSize, "%s", config.layouts[custom].name);
  } else {
    snprintf(out, outSize, tr(STR_HOME_CUSTOM_LAYOUT_FORMAT), custom + 1);
  }
}

bool pageNameTaken(const BookOrbitHomePages::Config& config, const int page) {
  char name[BookOrbitHomePages::kNameSize];
  char other[BookOrbitHomePages::kNameSize];
  formatPageName(config, page, name, sizeof(name));
  for (int i = 0; i < config.pageCount; i++) {
    if (i == page) continue;
    formatPageName(config, i, other, sizeof(other));
    if (BookOrbitHomePages::sameName(name, other)) return true;
  }
  return false;
}

bool layoutNameTaken(const BookOrbitHomePages::Config& config, const int index) {
  using BookOrbitHomePages::Layout;
  if (index < 0 || index >= BookOrbitHomePages::kMaxCustomLayouts) return false;
  const BookOrbitHomePages::CustomLayout& custom = config.layouts[index];
  // Unnamed, its number keeps it apart.
  if (custom.count == 0 || custom.name[0] == '\0') return false;
  for (int layout = 0; layout < static_cast<int>(Layout::Count); layout++) {
    if (BookOrbitHomePages::sameName(custom.name, I18N.get(layoutName(static_cast<Layout>(layout))))) return true;
  }
  char other[BookOrbitHomePages::kNameSize];
  for (int i = 0; i < BookOrbitHomePages::kMaxCustomLayouts; i++) {
    if (i == index) continue;
    formatLayoutName(config, BookOrbitHomePages::customLayout(i), other, sizeof(other));
    if (BookOrbitHomePages::sameName(custom.name, other)) return true;
  }
  return false;
}

int layoutNameClash(const BookOrbitHomePages::Config& config) {
  for (int i = 0; i < BookOrbitHomePages::kMaxCustomLayouts; i++) {
    if (layoutNameTaken(config, i)) return i;
  }
  return -1;
}

StrId widgetName(const BookOrbitHomePages::Widget widget) {
  using Widget = BookOrbitHomePages::Widget;
  switch (widget) {
    case Widget::None:
    case Widget::Count:
      break;
    case Widget::CurrentBook:
      return StrId::STR_HOME_CURRENT_BOOK;
    case Widget::AlsoReading:
      return StrId::STR_HOME_ALSO_READING;
    case Widget::Streak:
      return StrId::STR_HOME_STREAK;
    case Widget::Week:
      return StrId::STR_HOME_THIS_WEEK;
    case Widget::Goal:
      return StrId::STR_HOME_YEARLY_GOAL;
    case Widget::Forecast:
      return StrId::STR_HOME_FINISH_BY;
    case Widget::Year:
      return StrId::STR_HOME_YEAR_IN_READING;
    case Widget::TimeOfDay:
      return StrId::STR_HOME_TIME_OF_DAY;
    case Widget::Weekdays:
      return StrId::STR_HOME_WEEKDAYS;
    case Widget::Records:
      return StrId::STR_HOME_RECORDS;
    case Widget::Activity:
      return StrId::STR_HOME_ACTIVITY;
    case Widget::Highlight:
      return StrId::STR_HOME_HIGHLIGHT;
    case Widget::Badge:
      return StrId::STR_HOME_NEXT_BADGE;
    case Widget::Shelf:
      return StrId::STR_LIBRARY;  // the widget list names each kind of shelf instead
    case Widget::Catalog:
      return StrId::STR_HOME_CATALOG;
    case Widget::Authors:
      return StrId::STR_HOME_AUTHORS;
    case Widget::Series:
      return StrId::STR_HOME_SERIES;
    case Widget::Card:
      return StrId::STR_HOME_ON_CARD;
    case Widget::BookOrbit:
      return StrId::STR_BOOKORBIT;
    case Widget::Today:
      return StrId::STR_HOME_TODAY;
    case Widget::Battery:
      return StrId::STR_BATTERY;
    case Widget::UpdateReady:
      return StrId::STR_HOME_UPDATES;
    case Widget::Shortcuts:
      return StrId::STR_HOME_SHORTCUTS;
    case Widget::BatteryUse:
      return StrId::STR_BATTERY_USE;
    case Widget::PeekPage:
      return StrId::STR_HOME_PEEK_PAGE;
    case Widget::DogEars:
      return StrId::STR_HOME_DOG_EARS;
    case Widget::WordsLookedUp:
      return StrId::STR_HOME_WORDS_LOOKED_UP;
    case Widget::BookStats:
      return StrId::STR_HOME_BOOK_STATS;
    case Widget::NextInSeries:
      return StrId::STR_HOME_NEXT_IN_SERIES;
    case Widget::ThisMonth:
      return StrId::STR_HOME_THIS_MONTH;
    case Widget::ReadingSpeed:
      return StrId::STR_HOME_READING_SPEED;
    case Widget::FinishedThisYear:
      return StrId::STR_HOME_FINISHED_THIS_YEAR;
    case Widget::MostRead:
      return StrId::STR_HOME_MOST_READ;
    case Widget::RateThese:
      return StrId::STR_HOME_RATE_THESE;
    case Widget::Favourites:
      return StrId::STR_HOME_FAVOURITES;
    case Widget::RatingsSummary:
      return StrId::STR_HOME_RATINGS_SUMMARY;
    case Widget::Downloads:
      return StrId::STR_HOME_DOWNLOADS;
    case Widget::PickForMe:
      return StrId::STR_HOME_PICK_FOR_ME;
    case Widget::GatheringDust:
      return StrId::STR_HOME_GATHERING_DUST;
    case Widget::ToReadPile:
      return StrId::STR_HOME_TO_READ;
    case Widget::SeriesProgress:
      return StrId::STR_HOME_SERIES_PROGRESS;
  }
  return StrId::STR_HOME_EMPTY_SLOT;
}

void formatTileSize(const unsigned columns, const unsigned rows, char* out, const size_t outSize) {
  snprintf(out, outSize, "%u\xC3\x97%u", columns, rows);
}

}  // namespace BookOrbitHomeText
