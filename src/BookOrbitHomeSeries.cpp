#include "BookOrbitHomeSeries.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryFormat.h>
#include <LibraryIndexFile.h>
#include <LibrarySeries.h>
#include <LibraryText.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "RecentBooksStore.h"
#include "network/BookOrbitCatalogClient.h"
#include "util/SeriesNextFinder.h"

namespace {
constexpr char kPath[] = "/.crosspoint/home_series.bin";
constexpr char kTmpPath[] = "/.crosspoint/home_series.tmp";
constexpr char kMagic[4] = {'H', 'S', 'R', '1'};
constexpr size_t kMaxSaved = 8192;
constexpr size_t kMaxTitle = 96;
// The recent books looked at for a series, the current one first (as the card's own pass).
constexpr size_t kLookups = 4;
// A series is a few listing pages at most.
constexpr int kMaxPages = 5;

// Little-endian, strings as a u8 length then bytes.
void putText(std::string& out, const std::string& text) {
  const auto length = static_cast<uint8_t>(std::min<size_t>(text.size(), UINT8_MAX));
  out.push_back(static_cast<char>(length));
  out.append(text.data(), length);
}

template <typename T>
void putValue(std::string& out, const T value) {
  out.append(reinterpret_cast<const char*>(&value), sizeof(value));
}

class Reader {
 public:
  Reader(const char* data, const size_t size) : at(data), end(data + size) {}
  template <typename T>
  T value() {
    T v{};
    if (static_cast<size_t>(end - at) < sizeof(v)) {
      ok = false;
      return v;
    }
    memcpy(&v, at, sizeof(v));
    at += sizeof(v);
    return v;
  }
  void text(std::string& out) {
    const auto length = value<uint8_t>();
    if (!ok || static_cast<size_t>(end - at) < length) {
      ok = false;
      return;
    }
    out.assign(at, length);
    at += length;
  }
  bool ok = true;

 private:
  const char* at;
  const char* end;
};

// The first of the recent books in a series: its path, series and number.
bool seriesBeingRead(std::string& path, SeriesNextFinder::Result& found) {
  const auto& recent = RECENT_BOOKS.getBooks();
  for (size_t i = 0; i < recent.size() && i < kLookups; i++) {
    if (!FsHelpers::hasEpubExtension(recent[i].path)) continue;
    found = SeriesNextFinder::find(recent[i].path);
    if (found.series.empty()) continue;
    path = recent[i].path;
    return true;
  }
  return false;
}

// The copy of the series' book at that position on the card, from the Library index.
std::string pathOnCard(library::LibraryIndexFile& index, const std::string& series, const uint32_t position) {
  if (position == library::CLIX_UNKNOWN_SERIES_POSITION || position == 0) return {};
  library::SeriesBook found;
  if (!library::findNextInSeries(index, series, position - 1, found) || found.position != position) return {};
  return Storage.exists(found.path.c_str()) ? found.path : std::string{};
}
}  // namespace

bool BookOrbitHomeSeries::load() {
  *this = BookOrbitHomeSeries{};
  if (!Storage.exists(kPath)) return false;
  std::string saved;
  FsFile file;
  if (!Storage.openFileForRead("HOME", kPath, file)) return false;
  const size_t size = std::min<size_t>(file.fileSize(), kMaxSaved);
  saved.resize(size);
  const int got = file.read(&saved[0], size);
  file.close();
  if (got != static_cast<int>(size) || size < sizeof(kMagic) || memcmp(saved.data(), kMagic, sizeof(kMagic)) != 0) {
    LOG_ERR("HOME", "Unreadable %s", kPath);
    return false;
  }

  Reader r(saved.data() + sizeof(kMagic), size - sizeof(kMagic));
  std::string forPath;
  std::string forNumber;
  r.text(name);
  r.text(forPath);
  r.text(forNumber);
  total = r.value<uint16_t>();
  finished = r.value<uint16_t>();
  first = r.value<uint16_t>();
  count = std::min<uint8_t>(r.value<uint8_t>(), kBooks);
  for (int i = 0; i < count && r.ok; i++) {
    Book& book = books[i];
    book.id = r.value<int64_t>();
    r.text(book.number);
    r.text(book.title);
    book.finished = r.value<uint8_t>() != 0;
    book.position = library::parseSeriesPosition(book.number);
  }
  if (!r.ok || name.empty()) {
    LOG_ERR("HOME", "Damaged %s", kPath);
    *this = BookOrbitHomeSeries{};
    return false;
  }

  // The book being read: the most recent one in this series, which may have come after the
  // one the list was fetched for.
  const auto& recent = RECENT_BOOKS.getBooks();
  const std::string folded = library::fold(name);
  std::string readingPath;
  std::string readingNumber;
  for (size_t i = 0; i < recent.size() && i < kLookups && readingPath.empty(); i++) {
    if (recent[i].path == forPath) {
      readingPath = forPath;
      readingNumber = forNumber;
    } else if (FsHelpers::hasEpubExtension(recent[i].path)) {
      const SeriesNextFinder::Result found = SeriesNextFinder::find(recent[i].path);
      if (!found.series.empty() && library::fold(found.series) == folded) {
        readingPath = recent[i].path;
        readingNumber = found.seriesIndex;
      }
    }
  }
  if (readingPath.empty()) {
    LOG_INF("HOME", "Home series: '%s' is not in the recent books", name.c_str());
    *this = BookOrbitHomeSeries{};
    return false;
  }
  valid = true;

  const uint32_t reading = library::parseSeriesPosition(readingNumber);
  library::LibraryIndexFile index;
  const bool indexed = Storage.exists(library::libraryIndexPath()) && index.open(library::libraryIndexPath());
  for (int i = 0; i < count; i++) {
    Book& book = books[i];
    if (reading != library::CLIX_UNKNOWN_SERIES_POSITION && book.position == reading) {
      if (current < 0) current = static_cast<int8_t>(i);
      book.path = readingPath;
    } else if (indexed) {
      book.path = pathOnCard(index, name, book.position);
    }
  }
  if (current >= 0) {
    for (int i = current + 1; i < count && next < 0; i++) {
      if (books[i].position != library::CLIX_UNKNOWN_SERIES_POSITION && books[i].position > reading) {
        next = static_cast<int8_t>(i);
      }
    }
  }
  LOG_INF("HOME", "Home series: '%s' %u books, %u read, reading #%s (%d), next %d", name.c_str(),
          static_cast<unsigned>(total), static_cast<unsigned>(finished), readingNumber.c_str(), current, next);
  return true;
}

bool BookOrbitHomeSeries::refresh() {
  std::string forPath;
  SeriesNextFinder::Result found;
  if (!seriesBeingRead(forPath, found)) {
    if (Storage.exists(kPath)) Storage.remove(kPath);
    LOG_INF("BookOrbit", "Home series: no recent book in a series");
    return true;
  }

  BookOrbitBookQuery query;
  query.sort = "series";
  query.series = found.series;
  std::vector<BookOrbitCatalogBook> listed;
  int listedTotal = 0;
  BookOrbitBookPage page;
  for (int number = 1; number <= kMaxPages; number++) {
    if (!BookOrbitCatalogClient::fetchBooks(query, number, page)) {
      LOG_ERR("BookOrbit", "Home series: listing '%s' failed", found.series.c_str());
      return false;
    }
    if (number == 1) {
      listedTotal = page.total;
      listed.reserve(static_cast<size_t>(std::min(listedTotal, kMaxPages * BookOrbitCatalogClient::PAGE_SIZE)));
    }
    for (BookOrbitCatalogBook& book : page.books) listed.push_back(std::move(book));
    const int pageSize = std::max(page.pageSize, 1);
    if (page.books.empty() || number * pageSize >= page.total) break;
  }
  if (listed.empty()) {
    // BookOrbit knows the series by another name, or not at all: the card's own count stays.
    if (Storage.exists(kPath)) Storage.remove(kPath);
    LOG_INF("BookOrbit", "Home series: BookOrbit lists no '%s'", found.series.c_str());
    return true;
  }

  // In the series' order, unnumbered books last; a window that keeps the book being read.
  std::stable_sort(listed.begin(), listed.end(), [](const BookOrbitCatalogBook& a, const BookOrbitCatalogBook& b) {
    return library::parseSeriesPosition(a.seriesIndex) < library::parseSeriesPosition(b.seriesIndex);
  });
  const uint32_t reading = library::parseSeriesPosition(found.seriesIndex);
  size_t readingAt = 0;
  while (readingAt < listed.size() && library::parseSeriesPosition(listed[readingAt].seriesIndex) < reading) {
    readingAt++;
  }
  constexpr size_t kKept = static_cast<size_t>(kBooks);
  const size_t windowStart =
      listed.size() <= kKept ? 0 : std::min(readingAt > kKept / 2 ? readingAt - kKept / 2 : 0, listed.size() - kKept);
  const size_t kept = std::min(listed.size() - windowStart, kKept);
  const auto readCount = static_cast<uint16_t>(
      std::count_if(listed.begin(), listed.end(), [](const BookOrbitCatalogBook& book) { return book.finished; }));

  std::string out(kMagic, sizeof(kMagic));
  putText(out, found.series);
  putText(out, forPath);
  putText(out, found.seriesIndex);
  putValue(out, static_cast<uint16_t>(
                    std::min<int>(std::max<int>(listedTotal, static_cast<int>(listed.size())), UINT16_MAX)));
  putValue(out, readCount);
  putValue(out, static_cast<uint16_t>(windowStart));
  putValue(out, static_cast<uint8_t>(kept));
  for (size_t i = windowStart; i < windowStart + kept; i++) {
    const BookOrbitCatalogBook& book = listed[i];
    putValue(out, static_cast<int64_t>(book.id));
    putText(out, book.seriesIndex);
    putText(out, book.title.size() > kMaxTitle ? book.title.substr(0, kMaxTitle) : book.title);
    putValue(out, static_cast<uint8_t>(book.finished ? 1 : 0));
  }

  FsFile file;
  if (!Storage.openFileForWrite("BookOrbit", kTmpPath, file)) return false;  // logged by the storage layer
  const bool written = file.write(out.data(), out.size()) == out.size();
  file.close();
  Storage.remove(kPath);
  if (!written || !Storage.rename(kTmpPath, kPath)) {
    LOG_ERR("BookOrbit", "Cannot save %s", kPath);
    Storage.remove(kTmpPath);
    return false;
  }
  LOG_INF("BookOrbit", "Home series: '%s' %d books, %u read, saved %u", found.series.c_str(), listedTotal,
          static_cast<unsigned>(readCount), static_cast<unsigned>(kept));
  return true;
}
