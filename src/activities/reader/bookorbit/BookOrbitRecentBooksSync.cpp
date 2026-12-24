#include "BookOrbitRecentBooksSync.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <ctime>
#include <memory>
#include <optional>
#include <vector>

#include "BookOrbitBookmarkSync.h"
#include "BookOrbitHighlightSync.h"
#include "BookOrbitRemotePosition.h"
#include "BookOrbitStatsQueue.h"
#include "BookOrbitStatsUpload.h"
#include "BookOrbitSyncClient.h"
#include "BookOrbitSyncMarkerFile.h"
#include "BookOrbitSyncReporter.h"
#include "CrossPointSettings.h"
#include "KOReaderDocumentId.h"
#include "ProgressMapper.h"
#include "RecentBooksStore.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/reader/EpubReaderUtils.h"
#include "network/BookReadingChoiceSync.h"
#include "network/SavedWifiConnect.h"
#include "util/BookContentId.h"
#include "util/BookOrbitSmartSync.h"
#include "util/BookReadingChoice.h"
#include "util/BookSaveTime.h"

namespace BookOrbitRecentBooksSync {
namespace {

enum class Outcome : uint8_t {
  Unchanged,  // both sides at the same place, or nothing to compare
  Applied,    // the server's newer position saved here
  Uploaded,   // this device's newer position sent up
  Left,       // nothing decides it alone: the next manual sync asks
  Stopped,    // a wake press: the next sync takes it up again
  Failed,
};

const char* outcomeName(const Outcome outcome) {
  switch (outcome) {
    case Outcome::Unchanged:
      return "in step";
    case Outcome::Applied:
      return "took the server's newer position";
    case Outcome::Uploaded:
      return "sent this device's newer position";
    case Outcome::Left:
      return "left for a manual sync";
    case Outcome::Stopped:
      return "stopped for a wake press";
    case Outcome::Failed:
      return "failed";
  }
  return "?";
}

Outcome applyRemote(const Epub& epub, const std::string& stateDir, const KOReaderProgress& remote,
                    const CrossPointPosition& position) {
  const int pageCount = std::max(position.totalPages, position.pageNumber + 1);
  const std::optional<uint32_t> visibleTextOffset =
      position.hasVisibleTextOffset ? std::optional<uint32_t>(position.visibleTextOffset) : std::nullopt;
  if (!EpubReaderUtils::saveProgress(epub, position.spineIndex, position.pageNumber, pageCount, visibleTextOffset)) {
    LOG_ERR("BookOrbit", "Could not save the server's position for %s", epub.getPath().c_str());
    return Outcome::Failed;
  }
  RecentBookProgress::saveCachedEpubPercent(epub, position.spineIndex, position.pageNumber, pageCount);
  // The position here is now the server's save, of the server's date.
  BookSaveTime::record(stateDir, remote.timestamp);
  BookOrbitSyncMarkerFile::write(stateDir, remote.timestamp, {position.spineIndex, position.pageNumber, pageCount});
  return Outcome::Applied;
}

Outcome uploadLocal(std::shared_ptr<Epub>& epub, const std::string& stateDir, const std::string& documentHash,
                    const EpubReaderUtils::Progress& progress, const BookOrbitSmartSync::Position& local) {
  CrossPointPosition position{local.spineIndex, local.pageNumber, local.pageCount};
  if (progress.hasVisibleTextOffset) {
    position.visibleTextOffset = progress.visibleTextOffset;
    position.hasVisibleTextOffset = true;
  }
  const KOReaderPosition mapped = ProgressMapper::toKOReader(epub, position);
  epub.reset();  // the request needs the heap more than the book
  if (!mapped.valid || mapped.xpath.empty()) {
    LOG_ERR("BookOrbit", "No structural position to send for %s", documentHash.c_str());
    return Outcome::Failed;
  }
  KOReaderProgress upload{};
  upload.document = documentHash;
  upload.progress = mapped.xpath;
  upload.percentage = mapped.percentage;
  upload.device = SETTINGS.getEffectiveDeviceName();
  upload.timestamp = time(nullptr);
  const BookOrbitSyncClient::Error result = BookOrbitSyncClient::updateProgress(upload);
  if (result != BookOrbitSyncClient::OK) {
    LOG_ERR("BookOrbit", "Progress upload failed (result=%d http=%d)", static_cast<int>(result),
            BookOrbitSyncClient::lastHttpCode);
    return Outcome::Failed;
  }
  BookOrbitSyncMarkerFile::write(stateDir, upload.timestamp, local);
  return Outcome::Uploaded;
}

// Nothing is on screen: only the wake press matters.
class QuietReporter final : public BookOrbitSyncReporter {
 public:
  explicit QuietReporter(bool (*stop)()) : stop(stop) {}
  void beginPhase(const char*, size_t) override {}
  void reportProgress(size_t, size_t) override {}
  void endPhase() override {}
  bool wakeRequested() const override { return stop(); }

 private:
  bool (*stop)();
};

// The book's reading stats, highlights and bookmarks, in the open book's order (see
// BookOrbitSyncActivity::exchangeReadingData()). Whatever fails here waits for the book's
// next sync and leaves its position to go on alone.
void exchangeReadingData(GfxRenderer& renderer, const std::string& path, const std::string& documentHash,
                         bool (*stop)()) {
  QuietReporter reporter(stop);
  std::shared_ptr<Epub> epub;
  const auto loadEpub = [&epub, &path] {
    if (epub) return true;
    epub = std::make_shared<Epub>(path, "/.crosspoint");
    epub->setupCacheDir();
    if (epub->load(true, true)) return true;
    LOG_ERR("BookOrbit", "Could not load %s to place what the server sent; it stays pending", path.c_str());
    epub.reset();
    return false;
  };

  const size_t statsAccepted = BookOrbitStatsUpload::uploadQueued(path, documentHash, reporter);
  if (stop()) return;

  const bool serverAcceptsSidecar = BookOrbitSyncClient::acceptsSidecarState();
  // On the heap: the sync runs deep on the loop task's 8 KB stack.
  const auto highlights = makeUniqueNoThrow<BookOrbitHighlightSync>(path, documentHash);
  const auto bookmarks = makeUniqueNoThrow<BookOrbitBookmarkSync>(path, documentHash);
  if (!highlights || !bookmarks) {
    LOG_ERR("BookOrbit", "OOM: highlights of %s wait for its next sync", path.c_str());
    return;
  }
  highlights->prepare(serverAcceptsSidecar);
  bookmarks->prepare(serverAcceptsSidecar);
  if (highlights->exchangeKeys()) {
    if (highlights->hasIncoming()) {
      if (loadEpub()) {
        highlights->drainIncoming(*epub, reporter);
        epub.reset();
      } else {
        highlights->discardIncoming();
      }
    }
    if (stop()) return;
    highlights->sendBacklog(reporter);
  }
  if (stop()) return;
  bookmarks->exchange();
  if (stop()) return;
  if (bookmarks->hasIncoming() && loadEpub()) bookmarks->applyIncoming(epub, renderer);
  LOG_INF("BookOrbit", "Recent book %s: sent %u reading events, %u highlights, %u bookmarks", path.c_str(),
          static_cast<unsigned>(statsAccepted), static_cast<unsigned>(highlights->sent()),
          static_cast<unsigned>(bookmarks->sent()));
  BookOrbitStatsUpload::recordSweep(!highlights->documentUnmatched(), statsAccepted, highlights->sent());
}

// One book, newest save winning. stop null: only ever takes the server's position.
Outcome syncBook(GfxRenderer& renderer, const std::string& path, bool (*stop)()) {
  const bool allowUpload = stop != nullptr;
  const std::string documentHash = KOReaderDocumentId::calculate(path);
  if (documentHash.empty()) {
    LOG_ERR("BookOrbit", "Could not hash %s", path.c_str());
    return Outcome::Failed;
  }
  KOReaderProgress remote{};
  const BookOrbitSyncClient::Error result = BookOrbitSyncClient::getProgress(documentHash, remote);
  const bool hasRemote = result == BookOrbitSyncClient::OK;
  if (!hasRemote && result != BookOrbitSyncClient::NOT_FOUND) {
    LOG_ERR("BookOrbit", "Progress fetch failed for %s (result=%d http=%d)", path.c_str(), static_cast<int>(result),
            BookOrbitSyncClient::lastHttpCode);
    return Outcome::Failed;
  }
  if (!hasRemote && !allowUpload) return Outcome::Unchanged;
  if (allowUpload) {
    BookReadingChoiceSync::send(path, documentHash);
  } else if (remote.percentage >= BookReadingChoice::FINISHED_PERCENTAGE &&
             BookReadingChoice::forPath(path).mode == BookReadingChoice::Mode::Asking) {
    // Finished on another reader and new on this one: it opens at its start, not its last page.
    BookReadingChoice::noteFinishedBefore(path);
    return Outcome::Unchanged;
  }

  // This device's side, read without loading the book.
  EpubReaderUtils::Progress progress;
  const bool hasLocal = EpubReaderUtils::loadProgress(path, Epub::resolveCachePathForFilePath(path, "/.crosspoint"),
                                                      progress, "BookOrbit");
  BookOrbitSmartSync::Position local{0, 0, 1};
  if (hasLocal) {
    local = {progress.spineIndex, progress.pageNumber, progress.hasPageCount ? std::max(1, progress.pageCount) : 1};
  }
  if (!hasRemote && !hasLocal) return Outcome::Unchanged;

  const std::string stateDir = BookContentId::bookStateDir(path);
  const BookOrbitSmartSync::Marker marker = BookOrbitSyncMarkerFile::read(stateDir);
  // Read here since its last sync. Before the position goes up: see recordSweep().
  const bool movedHere = hasLocal && marker.hasPosition() && !BookOrbitSmartSync::samePlace(local, marker.position());
  if (allowUpload && (movedHere || BookOrbitStatsQueue::queuedCount(stateDir) > 0)) {
    exchangeReadingData(renderer, path, documentHash, stop);
    if (stop()) return Outcome::Stopped;
  }
  // Neither side moved since the last sync: no need to load the book to know it.
  if (hasRemote && marker.timestamp == remote.timestamp && marker.hasPosition() &&
      BookOrbitSmartSync::samePlace(local, marker.position())) {
    return Outcome::Unchanged;
  }

  auto epub = std::make_shared<Epub>(path, "/.crosspoint");
  epub->setupCacheDir();
  // Builds the metadata cache when it was cleared since the book was last read, as the
  // reader would on opening it.
  if (!epub->load(true, true)) {
    LOG_ERR("BookOrbit", "Could not load %s to map its position", path.c_str());
    return Outcome::Failed;
  }
  if (local.spineIndex < 0 || local.spineIndex >= epub->getSpineItemsCount()) local = {0, 0, 1};

  if (!hasRemote) return uploadLocal(epub, stateDir, documentHash, progress, local);

  const CrossPointPosition remotePosition =
      BookOrbitRemotePosition::toLocal(epub, renderer, remote, local.spineIndex, local.pageCount);
  const BookOrbitSmartSync::Position remoteLocal{remotePosition.spineIndex, remotePosition.pageNumber,
                                                 remotePosition.totalPages};
  const int64_t localSavedAt = BookSaveTime::read(stateDir);
  LOG_DBG("BookOrbit", "%s: local %d/%d/%d saved %lld, server %d/%d/%d at %lld, last sync %lld", path.c_str(),
          local.spineIndex, local.pageNumber, local.pageCount, static_cast<long long>(localSavedAt),
          remoteLocal.spineIndex, remoteLocal.pageNumber, remoteLocal.pageCount,
          static_cast<long long>(remote.timestamp), static_cast<long long>(marker.timestamp));
  switch (BookOrbitSmartSync::decideNewestSave(local, remoteLocal, remote.timestamp, localSavedAt, marker)) {
    case BookOrbitSmartSync::Decision::AlreadySynced:
      BookOrbitSyncMarkerFile::write(stateDir, remote.timestamp, BookOrbitSmartSync::furtherOf(local, remoteLocal));
      return Outcome::Unchanged;
    case BookOrbitSmartSync::Decision::ApplyRemote:
      return applyRemote(*epub, stateDir, remote, remotePosition);
    case BookOrbitSmartSync::Decision::UploadLocal:
      if (!allowUpload) return Outcome::Unchanged;
      return uploadLocal(epub, stateDir, documentHash, progress, local);
    case BookOrbitSmartSync::Decision::AskNoHistory:
    case BookOrbitSmartSync::Decision::AskConflict:
      return Outcome::Left;
  }
  return Outcome::Left;
}

}  // namespace

bool syncRecentBooks(GfxRenderer& renderer, const std::string& skipPath, bool (*stop)()) {
  // Copied: a book's sync must not depend on the store staying as it is meanwhile.
  std::vector<std::string> paths;
  paths.reserve(MAX_BOOKS);
  for (const RecentBook& book : RECENT_BOOKS.getBooks()) {
    if (static_cast<int>(paths.size()) >= MAX_BOOKS) break;
    if (book.path == skipPath || !FsHelpers::hasEpubExtension(book.path)) continue;
    if (!Storage.exists(book.path.c_str())) continue;
    if (BookReadingChoice::isUnanswered(book.path)) continue;
    if (BookReadingChoice::isPreview(book.path)) {
      LOG_INF("BookOrbit", "Recent book %s: only previewed, not synced", book.path.c_str());
      continue;
    }
    paths.push_back(book.path);
  }
  if (paths.empty()) return true;
  LOG_INF("BookOrbit", "Recent books: syncing %u positions", static_cast<unsigned>(paths.size()));
  const BookOrbitSyncClient::Session session;  // one TLS session for every book
  bool anyThrough = false;
  for (const std::string& path : paths) {
    if (stop()) {
      LOG_INF("BookOrbit", "Recent books: stopped for a wake press");
      return true;
    }
    // A no-op while connected. Without it, a dropped connection costs every remaining book.
    if (!SavedWifiConnect::connect(stop)) {
      LOG_ERR("BookOrbit", "Recent books: Wi-Fi went down; the rest wait for the next sync");
      return anyThrough;
    }
    const Outcome outcome = syncBook(renderer, path, stop);
    if (outcome != Outcome::Failed) anyThrough = true;
    LOG_INF("BookOrbit", "Recent book %s: %s", path.c_str(), outcomeName(outcome));
  }
  return anyThrough;
}

bool pullBeforeOpening(GfxRenderer& renderer, const std::string& path) {
  if (!FsHelpers::hasEpubExtension(path) || !Storage.exists(path.c_str())) return false;
  if (BookReadingChoice::isPreview(path)) return false;
  const Outcome outcome = syncBook(renderer, path, nullptr);
  LOG_INF("BookOrbit", "Sync on open %s: %s", path.c_str(), outcomeName(outcome));
  return outcome == Outcome::Applied;
}

}  // namespace BookOrbitRecentBooksSync
