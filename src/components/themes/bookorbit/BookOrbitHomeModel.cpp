#include "BookOrbitHomeModel.h"

#include <Arduino.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <LibraryText.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstring>

#include "AppCapabilities.h"
#include "AppVersion.h"
#include "BookOrbitCredentialStore.h"
#include "BookOrbitDownloadIndex.h"
#include "BookmarkStore.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/PeekPage.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "network/BookRatings.h"
#include "network/FirmwareVersion.h"
#include "network/UpdateNotice.h"
#include "util/BookContentId.h"
#include "util/CardSpace.h"
#include "util/RecentBookData.h"
#include "util/SavedWords.h"
#include "util/SeriesNextFinder.h"

namespace {
// Every server book Home shows, asked about in one pass over the download index.
struct OnCard {
  static constexpr int CONTINUE = BookOrbitHomeSnapshot::CONTINUE_COUNT;
  static constexpr int SHELF_BOOKS = BookOrbitHomeShelf::BOOK_COUNT;
  static constexpr int BOOKS = CONTINUE + BookOrbitHomeSnapshot::SHELVES * SHELF_BOOKS;
  int64_t ids[BOOKS] = {};
  size_t count = 0;
  size_t continueCount = 0;             // the Continue Reading books come first in ids
  uint32_t found = 0;                   // bit i: ids[i] is on the card
  std::string continuePaths[CONTINUE];  // where they are, for the recent-book check

  bool has(const size_t i) const { return ((found >> i) & 1u) != 0; }
};
static_assert(OnCard::BOOKS <= 32, "one bit per book");
static_assert(OnCard::SHELF_BOOKS <= 8, "one bit per shelf entry");

// The last count, kept on the card so that waking from sleep does not count again. It
// is tied to the Library index it was counted with: a clean index of the same size and
// book count means no book came or went since (each such change dirties the index).
struct SavedCardSpace {
  static constexpr uint32_t MAGIC = 0x31534343;  // "CCS1"
  uint32_t magic = 0;
  uint32_t indexSize = 0;
  uint32_t bookCount = 0;
  uint64_t total = 0;
  uint64_t used = 0;
};
constexpr const char* CARD_SPACE_PATH = "/.crosspoint/card_space.bin";

// The current Library index, or zeros when it is stale or missing (count again).
SavedCardSpace currentIndexKey(const int bookCount) {
  SavedCardSpace key;
  if (bookCount < 0 || library::libraryIndexNeedsRefresh()) return key;
  HalFile index = Storage.open(library::libraryIndexPath());
  if (!index) return key;
  key.indexSize = static_cast<uint32_t>(index.fileSize());
  index.close();
  key.bookCount = static_cast<uint32_t>(bookCount);
  return key;
}

bool loadSavedCardSpace(const SavedCardSpace& key, uint64_t& total, uint64_t& used) {
  if (key.indexSize == 0 || !Storage.exists(CARD_SPACE_PATH)) return false;
  HalFile file;
  if (!Storage.openFileForRead("HOME", CARD_SPACE_PATH, file)) return false;
  SavedCardSpace saved;
  const bool ok = file.read(reinterpret_cast<uint8_t*>(&saved), sizeof(saved)) == static_cast<int>(sizeof(saved));
  file.close();
  if (!ok || saved.magic != SavedCardSpace::MAGIC || saved.indexSize != key.indexSize ||
      saved.bookCount != key.bookCount || saved.total == 0) {
    return false;
  }
  total = saved.total;
  used = saved.used;
  return true;
}

void saveCardSpace(SavedCardSpace key, const uint64_t total, const uint64_t used) {
  if (key.indexSize == 0 || total == 0) {
    if (Storage.exists(CARD_SPACE_PATH)) Storage.remove(CARD_SPACE_PATH);
    return;
  }
  key.magic = SavedCardSpace::MAGIC;
  key.total = total;
  key.used = used;
  HalFile file;
  if (!Storage.openFileForWrite("HOME", CARD_SPACE_PATH, file)) return;
  if (file.write(reinterpret_cast<const uint8_t*>(&key), sizeof(key)) != sizeof(key)) {
    LOG_ERR("HOME", "Could not save the card space count");
  }
  file.close();
}

// Counting the used space froze Home at every start on slow FAT32 cards (#110), so only
// exFAT cards get a storage bar (see CardSpace). The card is asked once per boot, and a
// wake from sleep reuses the last count while the books on the card are the same.
void readCardSpace(uint64_t& total, uint64_t& used, const int bookCount) {
  static bool read = false;
  static uint64_t cachedTotal = 0;
  static uint64_t cachedUsed = 0;
  if (!read) {
    read = true;
    const unsigned long start = millis();
#ifndef SIMULATOR
    // The host storage shim does not expose card capacity.
    if (CardSpace::isQuickToCount()) {
      const SavedCardSpace key = currentIndexKey(bookCount);
      if (!loadSavedCardSpace(key, cachedTotal, cachedUsed)) {
        cachedTotal = Storage.totalBytes();
        cachedUsed = Storage.usedBytes();
        saveCardSpace(key, cachedTotal, cachedUsed);
      }
    }
#else
    (void)bookCount;
#endif
    LOG_DBG("HOME", "Card space read in %lu ms (used=%llu total=%llu)", millis() - start,
            static_cast<unsigned long long>(cachedUsed), static_cast<unsigned long long>(cachedTotal));
  }
  total = cachedTotal;
  used = cachedUsed;
}
}  // namespace

void BookOrbitHomeModel::load(const BookOrbitHomeSource& source, const bool trackedStats) {
  data = source;
  showStats = trackedStats;
  hasAccount = BOOKORBIT_STORE.hasCredentials();
  hasToday = getCurrentLocalReadingStatsDateTimeAnyClock(today);

  snapshot.reset();
  if (hasAccount) {
    snapshot = makeUniqueNoThrow<BookOrbitHomeSnapshot>();
    if (snapshot && !BookOrbitHomeStore::load(*snapshot)) snapshot.reset();
  }

  cardBookCount = -1;
  serverBookCount = 0;
  cardTotalBytes = 0;
  cardUsedBytes = 0;

  bookProgress.fill(-1.0f);
  if (data.books != nullptr) {
    const size_t count = std::min<size_t>(data.books->size(), bookProgress.size());
    for (size_t i = 0; i < count; i++) {
      const RecentBook& book = (*data.books)[i];
      if (i == 0) {
        bookProgress[i] = data.currentBookProgress;
      } else {
        bookProgress[i] = FsHelpers::hasEpubExtension(book.path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                                 : RecentBookProgress::loadPercent(book);
      }
    }
  }
  computeRows();

  reading.compute(data, snapshot.get(), showStats, hasToday, today);
}

void BookOrbitHomeModel::computeRows() {
  rowCount = 0;
  rows.fill(Row{});
  const int localBooks = data.books != nullptr ? static_cast<int>(data.books->size()) : 0;
  for (int i = 1; i < localBooks && rowCount < static_cast<int>(rows.size()); i++) {
    Row& row = rows[static_cast<size_t>(rowCount++)];
    row.local = &(*data.books)[static_cast<size_t>(i)];
    row.progress = bookProgress[static_cast<size_t>(i)];
    row.onCard = true;
  }

  shelfOnCard.fill(0);
  if (!snapshot) return;

  const auto isRecentBook = [this, localBooks](const char* title, const std::string& path) {
    for (int i = 0; i < localBooks; i++) {
      const RecentBook& book = (*data.books)[static_cast<size_t>(i)];
      if (book.title == title || (!path.empty() && book.path == path)) return true;
    }
    return false;
  };
  OnCard onCard;
  const int continueCount = std::min<int>(snapshot->continueCount, OnCard::CONTINUE);
  for (int i = 0; i < continueCount; i++) onCard.ids[onCard.count++] = snapshot->continueReading[i].id;
  onCard.continueCount = onCard.count;
  const int shelfCount = std::min<int>(snapshot->shelfCount, BookOrbitHomeSnapshot::SHELVES);
  std::array<size_t, BookOrbitHomeSnapshot::SHELVES> shelfStart{};
  for (int s = 0; s < shelfCount; s++) {
    shelfStart[s] = onCard.count;
    const int books = std::min<int>(snapshot->shelves[s].count, OnCard::SHELF_BOOKS);
    for (int b = 0; b < books; b++) onCard.ids[onCard.count++] = snapshot->shelves[s].books[b].id;
  }
  BookOrbitDownloadIndex::lookupAll(
      onCard.ids, onCard.count,
      [](const size_t i, const std::string& path, void* context) {
        auto& on = *static_cast<OnCard*>(context);
        on.found |= 1u << i;
        if (i < on.continueCount) on.continuePaths[i] = path;
      },
      &onCard);

  for (int i = 0; i < continueCount && rowCount < static_cast<int>(rows.size()); i++) {
    const BookOrbitHomeBook& book = snapshot->continueReading[i];
    if (isRecentBook(book.title, onCard.continuePaths[i])) continue;  // empty when not on the card
    Row& row = rows[static_cast<size_t>(rowCount++)];
    row.remote = &book;
    row.remoteArg = i;
    row.progress = book.progress != BookOrbitHomeBook::NO_PROGRESS ? static_cast<float>(book.progress) : -1.0f;
    row.onCard = onCard.has(static_cast<size_t>(i));
  }
  for (int s = 0; s < shelfCount; s++) {
    BookOrbitHomeShelf& shelf = snapshot->shelves[s];
    const int books = std::min<int>(shelf.count, OnCard::SHELF_BOOKS);
    if (shelf.source.kind == BookOrbitHomeShelfKind::NEW_ON_READER) {
      // Every book here is on the card, so no checkmarks: one deleted since leaves the shelf.
      int kept = 0;
      for (int b = 0; b < books; b++) {
        if (onCard.has(shelfStart[s] + static_cast<size_t>(b))) shelf.books[kept++] = shelf.books[b];
      }
      shelf.count = static_cast<uint8_t>(kept);
      shelfOnCard[s] = 0;
      continue;
    }
    uint8_t mask = 0;
    for (int b = 0; b < books; b++) {
      if (onCard.has(shelfStart[s] + static_cast<size_t>(b))) mask |= static_cast<uint8_t>(1u << b);
    }
    shelfOnCard[s] = mask;
  }
}

void BookOrbitHomeModel::loadCard() {
  // Only the index header is read: the count as of the Library's last scan, no card walk.
  if (Storage.exists(library::libraryIndexPath())) {
    library::LibraryIndexFile index;
    if (index.open(library::libraryIndexPath())) cardBookCount = index.bookCount();
  }
  if (hasAccount) serverBookCount = static_cast<int32_t>(BookOrbitDownloadIndex::recordedCount());
  readCardSpace(cardTotalBytes, cardUsedBytes, cardBookCount);
}

void BookOrbitHomeModel::loadDevice() {
  const uint16_t percent = powerManager.getBatteryPercentage();
  device.batteryPercent = static_cast<uint8_t>(percent > 100 ? 100 : percent);
  device.charging = gpio.isUsbConnected();
  device.hasUsage = BatteryUsage::summarize(device.usage);
  device.runningBuild = firmware_version::parseBuildNumber(AppVersion::version());
  device.readyBuild = 0;
#if CROSSINK_APP_SLEEP_UPDATE_CHECK
  // A popup already answered with Later still counts: the build is still waiting.
  UpdateNotice::Notice notice;
  if (UpdateNotice::load(notice) && firmware_version::compare(notice.tag.c_str(), AppVersion::version()) > 0) {
    device.readyBuild = firmware_version::parseBuildNumber(notice.tag.c_str());
  }
#endif
}

namespace {
// Drops pronunciations ("/ˈlæntən/" or "[ˈlæntən]") from the tile's preview, in place: the
// UI font has no pronunciation symbols, and My Words shows them with the Dictionary Font.
void dropPronunciations(char* text) {
  char* out = text;
  for (const char* in = text; *in != '\0';) {
    const char close = *in == '/' ? '/' : *in == '[' ? ']' : '\0';
    const char* end = close != '\0' ? strchr(in + 1, close) : nullptr;
    const bool symbols =
        end && std::any_of(in + 1, end, [](const char c) { return (static_cast<unsigned char>(c) & 0x80) != 0; });
    if (!symbols) {
      *out++ = *in++;
      continue;
    }
    in = end + 1;
    while (*in == ' ') in++;  // the space after it; the one before it stays
  }
  *out = '\0';
}
}  // namespace

void BookOrbitHomeModel::loadSavedWords() {
  savedWords = WordsSummary{};
  // About 1.3 KB while it reads: on the heap, as Home's stack is the main task's.
  auto entries = makeUniqueNoThrow<SavedWords::Entry[]>(WordsSummary::kWords);
  if (!entries) {
    LOG_ERR("HOME", "OOM: saved words");
    return;
  }
  const int count = SavedWords::load(entries.get(), WordsSummary::kWords);
  for (int i = 0; i < count; i++) {
    snprintf(savedWords.words[i], WordsSummary::kWordSize, "%s", entries[i].word);
  }
  savedWords.count = static_cast<uint8_t>(count);
  LOG_INF("HOME", "Home words: %d", count);
  if (count == 0) return;
  snprintf(savedWords.book, sizeof(savedWords.book), "%s", entries[0].book);
  auto definition = makeUniqueNoThrow<char[]>(SavedWords::kDefinitionSize);
  if (definition && SavedWords::readDefinition(entries[0], definition.get(), SavedWords::kDefinitionSize)) {
    std::replace(definition.get(), definition.get() + strlen(definition.get()), '\n', ' ');
    dropPronunciations(definition.get());
    snprintf(savedWords.definition, sizeof(savedWords.definition), "%s", definition.get());
  }
}

void BookOrbitHomeModel::loadCurrentBook(const bool series) {
  book = CurrentBook{};
  if (!hasCurrentBook()) return;
  const std::string& path = data.books->front().path;
  if (!FsHelpers::hasEpubExtension(path)) return;
  book.epub = true;

  // The reader checks the pin against the book's spine when it opens it.
  const std::string stateDir = BookContentId::bookStateDirName(path);
  if (!stateDir.empty()) book.peekPinned = PeekPage::load(stateDir, UINT16_MAX).valid;

  Bookmark newest{};
  size_t dogEars = 0;
  if (BookmarkStore::peekNewest(path, "epub", newest, dogEars)) {
    book.dogEars = static_cast<uint16_t>(std::min<size_t>(dogEars, UINT16_MAX));
    snprintf(book.dogEarChapter, sizeof(book.dogEarChapter), "%s", newest.chapterTitle);
    snprintf(book.dogEarSnippet, sizeof(book.dogEarSnippet), "%s", newest.snippet);
  }

  LOG_INF("HOME", "Home book: peek %d, dog-ears %u", book.peekPinned ? 1 : 0, static_cast<unsigned>(book.dogEars));
  if (!series) return;
  SeriesNextFinder::Result next = SeriesNextFinder::find(path);
  book.series = std::move(next.series);
  book.seriesIndex = std::move(next.seriesIndex);
  book.nextPath = std::move(next.nextPath);
  book.nextTitle = std::move(next.nextTitle);
  book.nextIndex = std::move(next.nextIndex);
  LOG_INF("HOME", "Home book series: '%s' #%s, next on card: %s", book.series.c_str(), book.seriesIndex.c_str(),
          book.nextPath.empty() ? "none" : book.nextPath.c_str());
}

BookOrbitHomeModel::SeriesNext BookOrbitHomeModel::seriesNext() const {
  SeriesNext out;
  if (book.series.empty()) return out;
  if (series.valid && series.current >= 0 && library::fold(series.name) == library::fold(book.series)) {
    out.listed = true;
    if (series.next < 0) {
      out.last = true;
      return out;
    }
    const BookOrbitHomeSeries::Book& next = series.books[series.next];
    out.title = &next.title;
    out.number = &next.number;
    out.bookId = next.id;
    if (!next.path.empty()) out.path = &next.path;
    return out;
  }
  if (!book.nextPath.empty()) {
    out.title = &book.nextTitle;
    out.number = &book.nextIndex;
    out.path = &book.nextPath;
  }
  return out;
}

void BookOrbitHomeModel::loadRecentStats() {
  recentStats = RecentStats{};
  constexpr int kRanked = RecentStats::kRanked;
  // The whole recent list (up to 18), not the few books Home shows: one small file a book,
  // read only for a page that ranks them.
  const auto& books = RECENT_BOOKS.getBooks();
  const size_t count = std::min<size_t>(books.size(), UINT8_MAX);
  for (size_t i = 0; i < count; i++) {
    const BookReadingStats stats = RecentBookData::loadStats(books[i]);
    const auto index = static_cast<uint8_t>(i);
    // Most read: insert by time, keeping the kRanked largest.
    if (stats.totalReadingSeconds > 0) {
      int at = recentStats.mostReadCount;
      while (at > 0 && recentStats.mostReadSeconds[at - 1] < stats.totalReadingSeconds) at--;
      if (at < kRanked) {
        const int last = std::min(recentStats.mostReadCount, static_cast<uint8_t>(kRanked - 1));
        for (int j = last; j > at; j--) {
          recentStats.mostRead[j] = recentStats.mostRead[j - 1];
          recentStats.mostReadSeconds[j] = recentStats.mostReadSeconds[j - 1];
        }
        recentStats.mostRead[at] = index;
        recentStats.mostReadSeconds[at] = stats.totalReadingSeconds;
        if (recentStats.mostReadCount < kRanked) recentStats.mostReadCount++;
      }
    }
    // Finished this year: insert by the day it was finished, latest first.
    if (!stats.isCompleted || !hasToday || !stats.finishedDate.isValid() ||
        stats.finishedDate.year != today.date.year) {
      continue;
    }
    recentStats.finishedThisYear++;
    const uint32_t day = readingStatsDayIndex(stats.finishedDate);
    int at = recentStats.finishedCount;
    while (at > 0 && readingStatsDayIndex(recentStats.finishedOn[at - 1]) < day) at--;
    if (at >= kRanked) continue;
    const int last = std::min(recentStats.finishedCount, static_cast<uint8_t>(kRanked - 1));
    for (int j = last; j > at; j--) {
      recentStats.finished[j] = recentStats.finished[j - 1];
      recentStats.finishedOn[j] = recentStats.finishedOn[j - 1];
    }
    recentStats.finished[at] = index;
    recentStats.finishedOn[at] = stats.finishedDate;
    if (recentStats.finishedCount < kRanked) recentStats.finishedCount++;
  }
  LOG_INF("HOME", "Home recent stats: most read %u, finished this year %u",
          static_cast<unsigned>(recentStats.mostReadCount), static_cast<unsigned>(recentStats.finishedThisYear));
}

void BookOrbitHomeModel::loadRatings(const bool favourites, const bool toRate) {
  ratings = Ratings{};
#if CROSSINK_APP_BOOK_RATINGS
  // ~28 KB on the heap while Home opens, freed when this returns.
  BookRatings::ListStars stars;
  stars.reload();
  const BookRatings::Table* table = stars.loaded();
  if (table == nullptr) return;

  // The rated books, best first, then the most recently rated: the candidates for the list.
  constexpr int kCandidates = Ratings::kListed + 3;
  const BookRatings::Entry* best[kCandidates] = {};
  int bestCount = 0;
  for (size_t i = table->count; i > 0; i--) {
    const BookRatings::Entry& entry = table->entries[i - 1];
    if (entry.quarters == 0) continue;
    ratings.rated++;
    ratings.quarterSum += entry.quarters;
    const uint8_t whole = BookRatings::roundedStars(entry.quarters);
    if (whole >= 1 && whole <= 5) ratings.byStars[whole - 1]++;
    if (!favourites || entry.pathHash == 0) continue;
    int at = bestCount;
    while (at > 0 && best[at - 1]->quarters < entry.quarters) at--;
    if (at >= kCandidates) continue;
    for (int j = std::min(bestCount, kCandidates - 1); j > at; j--) best[j] = best[j - 1];
    best[at] = &entry;
    if (bestCount < kCandidates) bestCount++;
  }

  // Their titles and paths, from one pass over the Library index; a book no longer on the
  // card is left out.
  if (bestCount > 0 && Storage.exists(library::libraryIndexPath())) {
    library::LibraryIndexFile index;
    if (index.open(library::libraryIndexPath())) {
      Ratings::Book found[kCandidates];
      int foundCount = 0;
      library::ClixRecord record{};
      std::string author;
      for (uint16_t ordinal = 0; ordinal < index.bookCount() && foundCount < bestCount; ordinal++) {
        uint64_t pathHash = 0;
        if (!index.readRecord(ordinal, record) || !index.readPathHash(record, pathHash)) continue;
        for (int c = 0; c < bestCount; c++) {
          if (best[c]->pathHash != pathHash || !found[c].path.empty()) continue;
          if (index.readPath(record, found[c].path)) {
            index.readDisplayText(record, found[c].title, author);
            found[c].quarters = best[c]->quarters;
            foundCount++;
          }
          break;
        }
      }
      for (int c = 0; c < bestCount && ratings.favouriteCount < Ratings::kListed; c++) {
        if (!found[c].path.empty()) ratings.favourites[ratings.favouriteCount++] = std::move(found[c]);
      }
    }
  }

  // Finished books in the recent list with no rating yet: one small stats file a book.
  if (toRate) {
    for (const RecentBook& recent : RECENT_BOOKS.getBooks()) {
      if (!FsHelpers::hasEpubExtension(recent.path) || stars.quartersForBook(recent.path) != 0) continue;
      if (!RecentBookData::loadStats(recent).isCompleted) continue;
      ratings.toRateTotal++;
      if (ratings.toRateCount >= Ratings::kListed) continue;
      Ratings::Book& listed = ratings.toRate[ratings.toRateCount++];
      listed.path = recent.path;
      listed.title = BookOrbitHomeText::bookTitle(recent);
    }
  }
  LOG_INF("HOME", "Home ratings: %u rated, %u favourites, %u to rate", static_cast<unsigned>(ratings.rated),
          static_cast<unsigned>(ratings.favouriteCount), static_cast<unsigned>(ratings.toRateTotal));
#else
  (void)favourites;
  (void)toRate;
#endif
}

void BookOrbitHomeModel::loadDownloads() {
  autoDownload = BOOKORBIT_STORE.getAutoDownload();
  downloads = BookOrbitAutoDownload::loadLastPass();
  LOG_INF("HOME", "Home downloads: on %d, report %d, got %u, left %u", autoDownload ? 1 : 0, downloads.known ? 1 : 0,
          static_cast<unsigned>(downloads.summary.downloaded), static_cast<unsigned>(downloads.summary.left));
}

const BookOrbitHomeBook* BookOrbitHomeModel::catalogBook(const int arg) const {
  if (!snapshot || arg < 0) return nullptr;
  if (arg < kShelfArgBase) return &snapshot->continueReading[arg];
  const int shelf = (arg - kShelfArgBase) / BookOrbitHomeShelf::BOOK_COUNT;
  if (shelf >= snapshot->shelfCount || shelf >= BookOrbitHomeSnapshot::SHELVES) return nullptr;
  return &snapshot->shelves[shelf].books[(arg - kShelfArgBase) % BookOrbitHomeShelf::BOOK_COUNT];
}

int BookOrbitHomeModel::shelfIndex(const BookOrbitHomeShelfSource& source) const {
  if (!snapshot) return -1;
  const BookOrbitHomeShelf* shelf = BookOrbitHomeStore::findShelf(*snapshot, source);
  return shelf != nullptr ? static_cast<int>(shelf - snapshot->shelves) : -1;
}
