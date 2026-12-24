#include "BookFinishedMarks.h"

#include <BookOrbitSyncClient.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryFormat.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>

#include <algorithm>
#include <memory>

#include "BookOrbitCredentialStore.h"
#include "CrossPointSettings.h"
#include "activities/reader/BookReadingStats.h"
#include "util/BookContentId.h"
#include "util/BookReadingChoice.h"

namespace BookFinishedMarks {
namespace {

constexpr char TEMP_PATH[] = "/.crosspoint/finished_marks.tmp";
// Hashes per request: ~4 KB up, ~40 KB of book states down.
constexpr size_t SEND_BATCH = 100;

// The marks waiting on the card; an empty table without a (readable) file, nullptr when out of
// memory. On the heap: ~17 KB is too much for any task's stack, and it only lives for one call.
std::unique_ptr<Table> load() {
  auto table = makeUniqueNoThrow<Table>();
  if (!table) {
    LOG_ERR("MARK", "OOM: finished marks (%u bytes)", static_cast<unsigned>(sizeof(Table)));
    return nullptr;
  }
  if (!Storage.exists(PATH)) return table;
  HalFile file;
  if (!Storage.openFileForRead("MARK", PATH, file)) return table;
  FileHeader header;
  bool ok = file.read(reinterpret_cast<uint8_t*>(&header), sizeof(header)) == static_cast<int>(sizeof(header)) &&
            header.magic == MAGIC && header.count <= MAX_ENTRIES;
  const size_t bytes = ok ? header.count * sizeof(Entry) : 0;
  if (ok && bytes > 0) {
    ok = file.read(reinterpret_cast<uint8_t*>(table->entries), bytes) == static_cast<int>(bytes);
  }
  file.close();
  if (ok) {
    table->header = header;
  } else {
    LOG_ERR("MARK", "%s is damaged; the finished books are gathered again", PATH);
  }
  return table;
}

bool save(const Table& table) {
  if (!Storage.ensureDirectoryExists("/.crosspoint")) {
    LOG_ERR("MARK", "No /.crosspoint directory");
    return false;
  }
  HalFile file;
  if (!Storage.openFileForWrite("MARK", TEMP_PATH, file)) return false;
  const size_t bytes = sizeof(FileHeader) + table.header.count * sizeof(Entry);
  const bool written = file.write(reinterpret_cast<const uint8_t*>(&table), bytes) == bytes;
  const bool closed = file.close();
  if (!written || !closed) {
    LOG_ERR("MARK", "Could not write %s", TEMP_PATH);
    Storage.remove(TEMP_PATH);
    return false;
  }
  // The old file stays until the new one is complete.
  if (Storage.exists(PATH) && !Storage.remove(PATH)) {
    LOG_ERR("MARK", "Could not replace %s", PATH);
    return false;
  }
  if (!Storage.rename(TEMP_PATH, PATH)) {
    LOG_ERR("MARK", "Could not rename %s to %s", TEMP_PATH, PATH);
    return false;
  }
  return true;
}
static_assert(offsetof(Table, entries) == sizeof(FileHeader), "save() writes the table as it lies in memory");

// The marks of one request, and what BookOrbit answered about each.
struct Batch {
  struct Mark {
    char hash[HASH_LENGTH + 1];
    bool finished;
    bool settled;       // BookOrbit has the book as marked
    bool needsSending;  // BookOrbit knows the book and has it otherwise
    int64_t bookId;
  };
  Mark marks[SEND_BATCH];
  const char* hashes[SEND_BATCH];
  BookOrbitSyncClient::MatchQuery queries[SEND_BATCH];
  size_t count;

  Mark* find(const char* hash) {
    Mark* const end = marks + count;
    Mark* const mark = std::find_if(marks, end, [hash](const Mark& m) { return strcasecmp(m.hash, hash) == 0; });
    return mark == end ? nullptr : mark;
  }
};

// Settles what it can of the batch. False when the server or the network failed: the marks
// after it would fail the same way.
bool sendBatch(Batch& batch, bool (*stop)()) {
  const std::string deviceModel = SETTINGS.getEffectiveDeviceName();
  // What BookOrbit has first: a book it already turned to Read by its progress needs nothing,
  // and "unfinished" must not turn a book nobody read there into one being read.
  auto error = BookOrbitSyncClient::fetchBookStates(
      deviceModel, batch.hashes, batch.count,
      [](const char* hash, const BookOrbitSyncClient::BookState& state, void* context) {
        Batch::Mark* const mark = static_cast<Batch*>(context)->find(hash);
        if (mark == nullptr) return;
        mark->settled = state.finished == mark->finished;
        mark->needsSending = !mark->settled;
      },
      &batch);
  if (error != BookOrbitSyncClient::OK) {
    LOG_INF("MARK", "Finished marks wait: book states not read (err=%d, http=%d)", static_cast<int>(error),
            BookOrbitSyncClient::lastHttpCode);
    return false;
  }

  size_t queries = 0;
  for (size_t i = 0; i < batch.count; ++i) {
    if (batch.marks[i].needsSending) batch.queries[queries++] = {batch.marks[i].hash, nullptr, nullptr};
  }
  if (queries == 0) return true;
  // The status goes to a book id; a bare hash stays out of BookOrbit's "Books to Review".
  char libraryVersion[BookOrbitSyncClient::LIBRARY_VERSION_SIZE] = {};
  error = BookOrbitSyncClient::matchCheck(
      deviceModel, batch.queries, queries,
      [](const char* hash, const int64_t bookId, int64_t, void* context) {
        Batch::Mark* const mark = static_cast<Batch*>(context)->find(hash);
        if (mark != nullptr) mark->bookId = bookId;
      },
      &batch, libraryVersion);
  if (error != BookOrbitSyncClient::OK) {
    LOG_INF("MARK", "Finished marks wait: books not matched (err=%d, http=%d)", static_cast<int>(error),
            BookOrbitSyncClient::lastHttpCode);
    return false;
  }

  for (size_t i = 0; i < batch.count; ++i) {
    Batch::Mark& mark = batch.marks[i];
    if (!mark.needsSending || mark.bookId == 0) continue;
    // Marked before its preview started: held until the book is really being read.
    if (BookReadingChoice::isPreviewHash(mark.hash)) continue;
    if (stop && stop()) return false;
    error = BookOrbitSyncClient::setReadStatus(mark.bookId, mark.finished ? "read" : "reading");
    if (error == BookOrbitSyncClient::OK) {
      mark.settled = true;
      LOG_INF("MARK", "Finished mark sent: book %lld is %s", static_cast<long long>(mark.bookId),
              mark.finished ? "read" : "being read");
      continue;
    }
    LOG_INF("MARK", "Finished mark not sent: book %lld (err=%d, http=%d)", static_cast<long long>(mark.bookId),
            static_cast<int>(error), BookOrbitSyncClient::lastHttpCode);
    // A book that just left the library is its own problem; anything else is the server's.
    if (error != BookOrbitSyncClient::NOT_FOUND) return false;
  }
  return true;
}

}  // namespace

void record(const std::string& path, const bool finished) {
  if (!FsHelpers::hasEpubExtension(path) || !BOOKORBIT_STORE.hasCredentials()) return;
  if (BookReadingChoice::isPreview(path)) {
    LOG_INF("MARK", "Not for BookOrbit, only previewed: %s", path.c_str());
    return;
  }
  auto table = load();
  if (!table) return;
  if (!put(*table, BookContentId::contentHash(path), finished) || !save(*table)) {
    LOG_ERR("MARK", "BookOrbit will not hear that %s is %s", path.c_str(), finished ? "finished" : "unfinished");
    return;
  }
  LOG_INF("MARK", "Marked %s for BookOrbit: %s", finished ? "finished" : "unfinished", path.c_str());
  table.reset();
  // Wi-Fi is off in a book; from the Library or Browse Files, Wi-Fi at Home may be up.
  if (WiFi.status() == WL_CONNECTED) {
    const BookOrbitSyncClient::Session session;
    sendPending(nullptr);
  }
}

void forget(const std::string& path) {
  if (!Storage.exists(PATH)) return;
  auto table = load();
  if (!table) return;
  const int waiting = find(*table, BookContentId::contentHash(path).c_str());
  if (waiting < 0) return;
  removeAt(*table, static_cast<size_t>(waiting));
  if (save(*table)) LOG_INF("MARK", "Waiting mark dropped: %s", path.c_str());
}

bool queueEarlierMarks(bool (*stop)()) {
  if (!BOOKORBIT_STORE.hasCredentials()) return false;
  auto table = load();
  if (!table || table->header.earlierQueued) return false;
  library::LibraryIndexFile index;
  if (!index.open(library::libraryIndexPath())) {
    LOG_INF("MARK", "Earlier finished books wait for the Library index");
    return false;
  }
  size_t queued = 0;
  library::ClixRecord entry{};
  std::string path;
  for (uint16_t ordinal = 0; ordinal < index.bookCount(); ++ordinal) {
    if (stop && stop()) return false;  // nothing saved: the next sync starts over
    if (!index.readRecord(ordinal, entry) || !index.readPath(entry, path) || !FsHelpers::hasEpubExtension(path)) {
      continue;
    }
    if (!BookReadingStats::peekCompleted(Epub::resolveCachePathForFilePath(path, "/.crosspoint"))) continue;
    const std::string hash = BookContentId::contentHash(path);
    // A mark already waiting is newer than this look at the card.
    if (hash.size() != HASH_LENGTH || find(*table, hash.c_str()) >= 0) continue;
    // Opened since the reader asks how a book is read: its marks were recorded as they were made.
    if (BookReadingChoice::forPath(path).mode != BookReadingChoice::Mode::NotAsked) continue;
    if (put(*table, hash, true)) ++queued;
  }
  table->header.earlierQueued = 1;
  if (!save(*table)) return false;
  LOG_INF("MARK", "Queued %u books finished earlier", static_cast<unsigned>(queued));
  return queued > 0;
}

void sendPending(bool (*stop)()) {
  if (!BOOKORBIT_STORE.hasCredentials()) return;
  auto table = load();
  if (!table || table->header.count == 0) return;
  auto batch = makeUniqueNoThrow<Batch>();
  if (!batch) {
    LOG_ERR("MARK", "OOM: finished marks batch (%u bytes)", static_cast<unsigned>(sizeof(Batch)));
    return;
  }
  LOG_INF("MARK", "Finished marks: %u waiting for BookOrbit", static_cast<unsigned>(table->header.count));
  bool changed = false;
  bool ok = true;
  for (size_t next = 0; ok && next < table->header.count && !(stop && stop());) {
    batch->count = std::min(SEND_BATCH, table->header.count - next);
    for (size_t i = 0; i < batch->count; ++i) {
      const Entry& entry = table->entries[next + i];
      batch->marks[i] = {};
      memcpy(batch->marks[i].hash, entry.hash, HASH_LENGTH);
      batch->marks[i].finished = entry.finished != 0;
      batch->hashes[i] = batch->marks[i].hash;
    }
    ok = sendBatch(*batch, stop);
    // Backwards, so the entries not looked at yet keep their places.
    size_t kept = batch->count;
    for (size_t i = batch->count; i-- > 0;) {
      if (!batch->marks[i].settled) continue;
      removeAt(*table, next + i);
      --kept;
    }
    changed = changed || kept < batch->count;
    next += kept;
  }
  if (changed) save(*table);
  if (table->header.count > 0) {
    LOG_INF("MARK", "Finished marks: %u stay for the next sync", static_cast<unsigned>(table->header.count));
  }
}

}  // namespace BookFinishedMarks
