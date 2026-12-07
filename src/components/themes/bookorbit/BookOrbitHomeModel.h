#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "BookOrbitHomeCardBooks.h"
#include "BookOrbitHomeLayout.h"
#include "BookOrbitHomeReadingData.h"
#include "BookOrbitHomeSeries.h"
#include "BookOrbitHomeStore.h"
#include "RecentBooksStore.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "network/BookOrbitAutoDownload.h"
#include "util/BatteryUsage.h"

struct BookReadingStats;
struct GlobalReadingStats;

// What HomeActivity hands the BookOrbit Home. The pointers must stay valid until the
// next begin().
struct BookOrbitHomeSource {
  const std::vector<RecentBook>* books = nullptr;
  const GlobalReadingStats* stats = nullptr;
  const BookReadingStats* currentBookStats = nullptr;
  float currentBookProgress = -1.0f;
  const std::string* chapterTitle = nullptr;
  size_t recentBookCount = 0;
  // This device's own count, whichever stats are shown: the snapshot's baseline is one.
  uint32_t localFinishedBooks = 0;
};

// What the BookOrbit Home's pages show. load() reads it all from the SD card, so opening
// Home never waits on the network; the pages only read it.
class BookOrbitHomeModel {
 public:
  // An OpenCatalogBook stop's arg: the snapshot's lists laid end to end, Continue Reading
  // then each shelf.
  static constexpr int kShelfArgBase = BookOrbitHomeSnapshot::CONTINUE_COUNT;
  static constexpr int shelfArg(const int shelf, const int book) {
    return kShelfArgBase + shelf * BookOrbitHomeShelf::BOOK_COUNT + book;
  }

  // The rows under the current book: other recent books, then what the server says is
  // being read elsewhere. Exactly one of the two is set.
  struct Row {
    const RecentBook* local = nullptr;
    const BookOrbitHomeBook* remote = nullptr;
    int remoteArg = 0;
    float progress = -1.0f;
    bool onCard = false;
  };

  // trackedStats is SETTINGS.shouldTrackReadingStats(), read by the caller (see
  // BookOrbitHomeUi::begin()).
  void load(const BookOrbitHomeSource& source, bool trackedStats);

  // What the card holds, for the pages that show it: load() leaves it unread.
  void loadCard();

  // The reader itself, for the pages that show it: load() leaves it unread.
  void loadDevice();

  // The current book's pinned page, dog-ears and, when series is set, where its series goes
  // next: load() leaves them unread.
  void loadCurrentBook(bool series);

  // The newest words in My Words, from any book: load() leaves them unread.
  void loadSavedWords();

  // The recent books' own stats, for the tiles that rank them: load() leaves them unread.
  void loadRecentStats();

  // The ratings on the card, for the ratings tiles: load() leaves them unread. favourites
  // also finds the highest-rated books in the Library index, toRate the finished recent
  // books with no rating.
  void loadRatings(bool favourites, bool toRate);

  // Download Missing Books' last pass, for the Downloads tile: load() leaves it unread.
  void loadDownloads();

  // The card's unopened, dusty and series books (BookOrbitHomeCardBooks): load() leaves them
  // unread.
  void loadCardBooks() { cardBooks.load(today.date, hasToday); }

  // BookOrbit's list of the series being read (BookOrbitHomeSeries), for the series tiles:
  // load() leaves it unread, and series.valid stays false without a saved list.
  void loadSeries() { series.load(); }

  // The server book behind an OpenCatalogBook stop.
  const BookOrbitHomeBook* catalogBook(int arg) const;

  // The book after the current one in its series (loadCurrentBook(true)): from BookOrbit's
  // list when it holds the current book's series, else from the card.
  struct SeriesNext {
    bool listed = false;                  // from BookOrbit's list
    bool last = false;                    // BookOrbit lists nothing after the current book
    const std::string* title = nullptr;   // null when no next book is known
    const std::string* number = nullptr;  // its number in the series; may be empty
    const std::string* path = nullptr;    // its copy on the card; null when not there
    int64_t bookId = 0;                   // BookOrbit's id, to download it; 0 unknown
  };
  SeriesNext seriesNext() const;
  // Where the snapshot keeps the shelf listing that source; -1 before a sync fetched it.
  int shelfIndex(const BookOrbitHomeShelfSource& source) const;

  bool hasCurrentBook() const { return data.books != nullptr && !data.books->empty(); }
  // Today's weekday, 0 Monday to 6 Sunday; Sunday when the clock does not know.
  int dayOfWeek() const { return hasToday ? readingStatsDayOfWeekIndex(today.date) : 6; }

  // The rows and the shelves' on-card marks again, from the data already loaded.
  void refreshOnCard() { computeRows(); }

  BookOrbitHomeSource data;
  bool showStats = false;
  bool hasAccount = false;
  bool hasToday = false;
  ReadingStatsDateTime today;
  BookOrbitHomeReadingData reading;

  std::array<Row, BookOrbitHomeLayout::kMaxBooks - 1> rows{};
  int rowCount = 0;

  // Null without an account or before the first sync. About 2 KB for as long as Home is
  // open: on the heap so the other themes do not pay for it, and fallible because
  // Home has a full local page to fall back on.
  std::unique_ptr<BookOrbitHomeSnapshot> snapshot;
  std::array<uint8_t, BookOrbitHomeSnapshot::SHELVES> shelfOnCard{};  // bit per shelf entry
  // Books the Library's index counted on its last scan; -1 before the first one.
  int32_t cardBookCount = -1;
  int32_t serverBookCount = 0;  // catalog downloads recorded in BookOrbitDownloadIndex
  uint64_t cardTotalBytes = 0;  // 0 when the card did not say, or is FAT32 (see readCardSpace)
  uint64_t cardUsedBytes = 0;

  // What loadDevice() read: the battery, its recent drain, and the firmware's builds.
  struct Device {
    uint8_t batteryPercent = 0;
    bool charging = false;
    bool hasUsage = false;  // Battery Use's file was read
    BatteryUsage::Summary usage;
    int runningBuild = 0;  // 0 for a hand-built firmware
    int readyBuild = 0;    // a newer release the sleep sync's check found; 0 for none
  };
  Device device;

  // What loadCurrentBook() read about the current book, an EPUB.
  struct CurrentBook {
    bool epub = false;
    bool peekPinned = false;
    uint16_t dogEars = 0;
    char dogEarChapter[48] = {};  // the newest dog-ear's chapter and the words it starts on
    char dogEarSnippet[64] = {};
    std::string series;       // empty: in no series the reader knows of
    std::string seriesIndex;  // the current book's number in it; may be empty
    std::string nextPath;     // the next book of the series on the card; empty when none
    std::string nextTitle;
    std::string nextIndex;  // the next book's number in the series; may be empty
  };
  CurrentBook book;

  // What loadSavedWords() read: the newest words in My Words, of any book.
  struct WordsSummary {
    static constexpr int kWords = 8;
    static constexpr int kWordSize = 24;
    uint8_t count = 0;
    char words[kWords][kWordSize] = {};  // newest first
    char book[40] = {};                  // the newest word's book
    char definition[160] = {};           // the start of the newest word's definition, on one line
  };
  WordsSummary savedWords;

  // What loadRecentStats() found among the recent books, by their index in RECENT_BOOKS.
  struct RecentStats {
    static constexpr int kRanked = 5;
    uint8_t mostReadCount = 0;
    uint8_t mostRead[kRanked] = {};  // most time first
    uint32_t mostReadSeconds[kRanked] = {};
    uint8_t finishedCount = 0;  // finished this year, latest first
    uint8_t finished[kRanked] = {};
    ReadingStatsDate finishedOn[kRanked] = {};
    uint16_t finishedThisYear = 0;  // all of them, past the kRanked shown
  };
  RecentStats recentStats;

  // What loadRatings() read. Quarters are BookRatings' quarter stars, 0 to 20.
  struct Ratings {
    static constexpr int kListed = 5;
    struct Book {
      std::string path;
      std::string title;
      uint8_t quarters = 0;
    };
    uint16_t rated = 0;          // every rated book on the card
    uint32_t quarterSum = 0;     // for the average
    uint16_t byStars[5] = {};    // 1 to 5 stars, a half star counted with the star above
    uint8_t favouriteCount = 0;  // highest first
    Book favourites[kListed];
    uint8_t toRateCount = 0;   // finished recent books with no rating, most recent first
    uint16_t toRateTotal = 0;  // all of them, past the kListed listed
    Book toRate[kListed];
  };
  Ratings ratings;

  bool autoDownload = false;  // Download Missing Books is on
  BookOrbitAutoDownload::LastPass downloads;
  BookOrbitHomeCardBooks cardBooks;
  BookOrbitHomeSeries series;

 private:
  void computeRows();

  std::array<float, BookOrbitHomeLayout::kMaxBooks> bookProgress{};
};
