#include "BookOrbitHomeCardBooks.h"

#include <Arduino.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <LibrarySeries.h>
#include <LibraryText.h>
#include <Logging.h>
#include <Memory.h>
#include <ZipFile.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"

namespace {
using Book = BookOrbitHomeCardBooks::Book;
using State = BookOrbitHomeCardBooks::State;

constexpr char kCacheDir[] = "/.crosspoint";
constexpr char kSavedPath[] = "/.crosspoint/home_card_books.bin";
constexpr char kMagic[4] = {'H', 'C', 'B', '3'};
constexpr char kEpubPrefix[] = "epub_";
constexpr size_t kMaxTitle = 96;
constexpr size_t kMaxSaved = 4096;
constexpr uint16_t kNone = 0xFFFF;
// The recent books looked at for a series, the current one first.
constexpr int kSeriesLookups = 4;

// What the saved pass was made from: any change runs it again.
struct Key {
  uint32_t day = 0;
  uint16_t bookCount = 0;
  uint16_t nextFirstSeen = 0;
  uint32_t indexSize = 0;
  uint64_t recentFront = 0;  // the book last opened
  uint16_t recentCount = 0;
  uint8_t frontFinished = 0;  // finishing the book last opened changes the series' count
  bool operator==(const Key& other) const {
    return day == other.day && bookCount == other.bookCount && nextFirstSeen == other.nextFirstSeen &&
           indexSize == other.indexSize && recentFront == other.recentFront && recentCount == other.recentCount &&
           frontFinished == other.frontFinished;
  }
};

uint64_t pathHash(const std::string& path) { return ZipFile::fnvHash64(path.c_str(), path.size()); }

// The cache folders' path hashes, sorted: books without one were never opened here.
std::vector<uint64_t> listCachedBooks() {
  std::vector<uint64_t> hashes;
  HalFile dir = Storage.open(kCacheDir);
  if (!dir || !dir.isDirectory()) return hashes;
  char name[64];
  constexpr size_t prefix = sizeof(kEpubPrefix) - 1;
  for (HalFile entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    if (!entry.isDirectory() || entry.getName(name, sizeof(name)) <= prefix) continue;
    if (strncmp(name, kEpubPrefix, prefix) != 0) continue;
    char* end = nullptr;
    const uint64_t hash = strtoull(name + prefix, &end, 10);
    if (end != nullptr && *end == '\0') hashes.push_back(hash);
  }
  dir.close();
  std::sort(hashes.begin(), hashes.end());
  return hashes;
}

// FAT's packed date (date << 16 | time) as a day of ReadingStatsDate; false when unset.
bool fatDay(const uint32_t packed, ReadingStatsDate& out) {
  const uint16_t date = static_cast<uint16_t>(packed >> 16);
  out.year = static_cast<uint16_t>(1980 + (date >> 9));
  out.month = static_cast<uint8_t>((date >> 5) & 0x0F);
  out.day = static_cast<uint8_t>(date & 0x1F);
  return packed != 0 && out.isValid();
}

// The same order every day, a different book each: Knuth's multiplicative hash of the day.
uint16_t pickFor(const uint32_t day, const size_t count) {
  return static_cast<uint16_t>((day * 2654435761U) % static_cast<uint32_t>(count));
}

void readTitle(library::LibraryIndexFile& index, const library::ClixRecord& record, std::string& title) {
  std::string author;
  if (!index.readDisplayText(record, title, author)) title.clear();
  if (title.size() > kMaxTitle) title.resize(kMaxTitle);
}

// --- The saved pass: little-endian, strings as a u8 length then bytes. ---

class Writer {
 public:
  void bytes(const void* data, const size_t size) { out.append(static_cast<const char*>(data), size); }
  template <typename T>
  void value(const T v) {
    bytes(&v, sizeof(v));
  }
  void text(const std::string& s) {
    const auto length = static_cast<uint8_t>(std::min<size_t>(s.size(), UINT8_MAX));
    value(length);
    bytes(s.data(), length);
  }
  void book(const Book& b) {
    text(b.path);
    text(b.title);
    value(b.days);
    value(static_cast<uint8_t>(b.state));
    value(static_cast<uint8_t>(b.current ? 1 : 0));
  }
  std::string out;
};

class Reader {
 public:
  Reader(const char* data, const size_t size) : at(data), end(data + size) {}
  bool bytes(void* dst, const size_t size) {
    if (static_cast<size_t>(end - at) < size) return ok = false;
    memcpy(dst, at, size);
    at += size;
    return true;
  }
  template <typename T>
  T value() {
    T v{};
    bytes(&v, sizeof(v));
    return v;
  }
  void text(std::string& s) {
    const auto length = value<uint8_t>();
    if (!ok || static_cast<size_t>(end - at) < length) {
      ok = false;
      return;
    }
    s.assign(at, length);
    at += length;
  }
  void book(Book& b) {
    text(b.path);
    text(b.title);
    b.days = value<uint16_t>();
    const auto state = value<uint8_t>();
    b.state = state <= static_cast<uint8_t>(State::Finished) ? static_cast<State>(state) : State::Unread;
    b.current = value<uint8_t>() != 0;
  }
  bool ok = true;

 private:
  const char* at;
  const char* end;
};

void writeKey(Writer& w, const Key& key) {
  w.bytes(kMagic, sizeof(kMagic));
  w.value(key.day);
  w.value(key.bookCount);
  w.value(key.nextFirstSeen);
  w.value(key.indexSize);
  w.value(key.recentFront);
  w.value(key.recentCount);
  w.value(key.frontFinished);
}

Key readKey(Reader& r) {
  char magic[sizeof(kMagic)] = {};
  r.bytes(magic, sizeof(magic));
  if (memcmp(magic, kMagic, sizeof(kMagic)) != 0) r.ok = false;
  Key key;
  key.day = r.value<uint32_t>();
  key.bookCount = r.value<uint16_t>();
  key.nextFirstSeen = r.value<uint16_t>();
  key.indexSize = r.value<uint32_t>();
  key.recentFront = r.value<uint64_t>();
  key.recentCount = r.value<uint16_t>();
  key.frontFinished = r.value<uint8_t>();
  return key;
}

}  // namespace

const Book* BookOrbitHomeCardBooks::bookForArg(const int arg) const {
  if (arg == 0) return hasPick ? &pick : nullptr;
  if (arg >= kPileArg && arg < kPileArg + pileCount) return &pile[arg - kPileArg];
  if (arg >= kDustArg && arg < kDustArg + dustCount) return &dust[arg - kDustArg];
  if (arg >= kSeriesArg && arg < kSeriesArg + seriesCount) return &seriesBooks[arg - kSeriesArg];
  return nullptr;
}

void BookOrbitHomeCardBooks::load(const ReadingStatsDate& today, const bool hasToday) {
  *this = BookOrbitHomeCardBooks{};
  library::LibraryIndexFile index;
  if (!index.open(library::libraryIndexPath())) {
    LOG_INF("HOME", "Card books: no Library index");
    return;
  }
  indexed = true;
  Key key;
  key.day = hasToday ? readingStatsDayIndex(today) : 0;
  key.bookCount = index.bookCount();
  key.nextFirstSeen = index.header().nextFirstSeen;
  key.indexSize = index.header().selfSize;
  const auto& recent = RECENT_BOOKS.getBooks();
  key.recentFront = recent.empty() ? 0 : pathHash(recent.front().path);
  key.recentCount = static_cast<uint16_t>(recent.size());
  if (!recent.empty() && FsHelpers::hasEpubExtension(recent.front().path)) {
    key.frontFinished = BookReadingStats::peekCompleted(Epub::cachePathForFilePath(recent.front().path, kCacheDir));
  }

  // The saved pass, while it still holds.
  if (Storage.exists(kSavedPath)) {
    std::string saved;
    FsFile file;
    if (Storage.openFileForRead("HOME", kSavedPath, file)) {
      const size_t size = std::min<size_t>(file.fileSize(), kMaxSaved);
      saved.resize(size);
      const int got = file.read(&saved[0], size);
      file.close();
      if (got != static_cast<int>(size)) saved.clear();
    }
    Reader r(saved.data(), saved.size());
    if (!saved.empty() && readKey(r) == key && r.ok) {
      unstarted = r.value<uint16_t>();
      dusty = r.value<uint16_t>();
      hasPick = r.value<uint8_t>() != 0;
      r.book(pick);
      pileCount = std::min<uint8_t>(r.value<uint8_t>(), kPile);
      for (int i = 0; i < pileCount; i++) r.book(pile[i]);
      dustCount = std::min<uint8_t>(r.value<uint8_t>(), kDust);
      for (int i = 0; i < dustCount; i++) r.book(dust[i]);
      r.text(series);
      seriesTotal = r.value<uint16_t>();
      seriesRead = r.value<uint16_t>();
      seriesFirst = r.value<uint16_t>();
      seriesCount = std::min<uint8_t>(r.value<uint8_t>(), kSeries);
      for (int i = 0; i < seriesCount; i++) r.book(seriesBooks[i]);
      if (r.ok) return;
      LOG_ERR("HOME", "Card books: damaged %s, scanning again", kSavedPath);
      *this = BookOrbitHomeCardBooks{};
      indexed = true;
    }
  }

  const unsigned long startMs = millis();
  const std::vector<uint64_t> cached = listCachedBooks();

  // The series being read: the first recent book the index knows in one.
  library::SeriesBook reading;
  for (size_t i = 0; i < recent.size() && i < static_cast<size_t>(kSeriesLookups); i++) {
    if (library::findSeriesOf(index, recent[i].path, reading) && !reading.series.empty()) {
      series = reading.series;
      break;
    }
  }
  struct SeriesHit {
    uint32_t position;
    uint16_t ordinal;
    State state;
  };
  std::vector<SeriesHit> hits;
  std::vector<uint16_t> unread;  // newest arrival first
  unread.reserve(index.bookCount());

  auto checkpoints = makeUniqueNoThrow<uint32_t[]>(library::LibraryIndexFile::FOLDER_CHECKPOINT_COUNT);
  uint16_t stride = 0;
  if (checkpoints) index.buildFolderCheckpoints(checkpoints.get(), stride);
  const uint32_t todayIndex = hasToday ? readingStatsDayIndex(today) : 0;
  library::ClixRecord record{};
  std::string path;
  std::string bookSeries;
  // Series names match as the Library's series order and the end-of-book screen match them:
  // regardless of case and accents.
  const std::string foldedSeries = library::fold(series);
  std::string foldedBookSeries;
  for (uint16_t row = 0; row < index.bookCount(); row++) {
    const uint16_t ordinal = index.ordinalForRow(library::SortOrder::RecentDesc, row);
    if (ordinal == kNone || !index.readRecord(ordinal, record)) continue;
    const bool pathRead =
        checkpoints ? index.readPath(record, path, checkpoints.get(), stride) : index.readPath(record, path);
    if (!pathRead || !FsHelpers::hasEpubExtension(path)) continue;

    // Started: a progress file in the book's cache. When it last changed is when it was read.
    State state = State::Unread;
    uint32_t lastRead = 0;
    if (std::binary_search(cached.begin(), cached.end(), pathHash(path))) {
      const std::string cache = Epub::cachePathForFilePath(path, kCacheDir);
      HalFile progress = Storage.open((cache + "/progress.bin").c_str());
      if (progress) {
        lastRead = progress.modificationTime();
        progress.close();
        state = BookReadingStats::peekCompleted(cache) ? State::Finished : State::Started;
      }
    }
    if (state == State::Unread) unread.push_back(ordinal);

    ReadingStatsDate readOn;
    if (state == State::Started && hasToday && fatDay(lastRead, readOn) && readingStatsDayIndex(readOn) < todayIndex) {
      const uint32_t days = todayIndex - readingStatsDayIndex(readOn);
      if (days >= kDustDays) {
        dusty++;
        // Longest untouched first, keeping the kDust most.
        int at = dustCount;
        while (at > 0 && dust[at - 1].days < days) at--;
        if (at < kDust) {
          for (int j = std::min<int>(dustCount, kDust - 1); j > at; j--) dust[j] = std::move(dust[j - 1]);
          Book& book = dust[at];
          book.path = path;
          readTitle(index, record, book.title);
          book.days = static_cast<uint16_t>(std::min<uint32_t>(days, UINT16_MAX));
          book.state = state;
          if (dustCount < kDust) dustCount++;
        }
      }
    }

    if (!series.empty() && index.readSeries(record, bookSeries) && !bookSeries.empty()) {
      library::foldInto(bookSeries, foldedBookSeries);
      if (foldedBookSeries == foldedSeries) {
        uint32_t position = UINT32_MAX;
        index.readSeriesPosition(record, position);
        hits.push_back({position, ordinal, state});
      }
    }
  }

  unstarted = static_cast<uint16_t>(std::min<size_t>(unread.size(), UINT16_MAX));
  const auto fill = [&](const uint16_t ordinal, Book& book) {
    if (!index.readRecord(ordinal, record)) return false;
    const bool pathRead =
        checkpoints ? index.readPath(record, book.path, checkpoints.get(), stride) : index.readPath(record, book.path);
    if (!pathRead) return false;
    readTitle(index, record, book.title);
    return true;
  };
  if (!unread.empty()) hasPick = fill(unread[pickFor(todayIndex, unread.size())], pick);
  for (size_t i = 0; i < unread.size() && pileCount < kPile; i++) {
    if (fill(unread[i], pile[pileCount])) pileCount++;
  }

  // The series in its order, a window of it that keeps the book being read in sight.
  std::stable_sort(hits.begin(), hits.end(),
                   [](const SeriesHit& a, const SeriesHit& b) { return a.position < b.position; });
  seriesTotal = static_cast<uint16_t>(std::min<size_t>(hits.size(), UINT16_MAX));
  seriesRead = static_cast<uint16_t>(
      std::count_if(hits.begin(), hits.end(), [](const SeriesHit& hit) { return hit.state == State::Finished; }));
  const auto current =
      std::find_if(hits.begin(), hits.end(), [&](const SeriesHit& hit) { return hit.position == reading.position; });
  const size_t currentAt = current != hits.end() ? static_cast<size_t>(current - hits.begin()) : 0;
  const size_t first = hits.size() <= static_cast<size_t>(kSeries)
                           ? 0
                           : std::min(currentAt > 2 ? currentAt - 2 : 0, hits.size() - kSeries);
  seriesFirst = static_cast<uint16_t>(first);
  for (size_t i = first; i < hits.size() && seriesCount < kSeries; i++) {
    Book& book = seriesBooks[seriesCount];
    if (!fill(hits[i].ordinal, book)) continue;
    book.state = hits[i].state;
    book.current = book.path == reading.path;
    seriesCount++;
  }
  LOG_INF("HOME", "Card books: %u unopened, %u gathering dust, series '%s' %u of %u read, reading book %d (%lu ms)",
          static_cast<unsigned>(unstarted), static_cast<unsigned>(dusty), series.c_str(),
          static_cast<unsigned>(seriesRead), static_cast<unsigned>(seriesTotal),
          current != hits.end() ? static_cast<int>(currentAt) + 1 : 0, millis() - startMs);

  Writer w;
  writeKey(w, key);
  w.value(unstarted);
  w.value(dusty);
  w.value(static_cast<uint8_t>(hasPick ? 1 : 0));
  w.book(pick);
  w.value(pileCount);
  for (int i = 0; i < pileCount; i++) w.book(pile[i]);
  w.value(dustCount);
  for (int i = 0; i < dustCount; i++) w.book(dust[i]);
  w.text(series);
  w.value(seriesTotal);
  w.value(seriesRead);
  w.value(seriesFirst);
  w.value(seriesCount);
  for (int i = 0; i < seriesCount; i++) w.book(seriesBooks[i]);
  FsFile file;
  if (!Storage.openFileForWrite("HOME", kSavedPath, file)) return;  // logged by the storage layer
  if (file.write(w.out.data(), w.out.size()) != w.out.size()) LOG_ERR("HOME", "Short write on %s", kSavedPath);
  file.close();
}
