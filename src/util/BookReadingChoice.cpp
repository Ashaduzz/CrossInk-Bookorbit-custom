#include "BookReadingChoice.h"

#include <BookOrbitCredentialStore.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>

#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/EpubReaderUtils.h"
#include "network/BookFinishedMarks.h"
#include "network/BookRatings.h"
#include "util/BookContentId.h"
#include "util/BookSaveTime.h"
#include "util/InPlaceFileWrite.h"

namespace BookReadingChoice {

Choice read(const std::string& stateDir) {
  if (stateDir.empty()) return {};
  const std::string path = stateDir + FILE_NAME;
  if (!Storage.exists(path.c_str())) return {};
  FsFile file;
  if (!Storage.openFileForRead("RCH", path, file)) return {};
  uint8_t raw[SIZE] = {};
  const int length = file.read(raw, sizeof(raw));
  file.close();
  return decode(raw, length < 0 ? 0 : static_cast<size_t>(length));
}

bool write(const std::string& stateDir, const Choice& choice) {
  if (stateDir.empty()) {
    LOG_ERR("RCH", "No state directory for the reading choice");
    return false;
  }
  uint8_t raw[SIZE];
  encode(choice, raw);
  const std::string path = stateDir + FILE_NAME;
  if (writeFileInPlace("RCH", path.c_str(), raw, sizeof(raw))) return true;
  LOG_ERR("RCH", "Could not write %s", path.c_str());
  return false;
}

Choice forPath(const std::string& path) {
  if (!FsHelpers::hasEpubExtension(path)) return {};
  return read(BookContentId::bookStateDirName(path));
}

bool isPreview(const std::string& path) { return forPath(path).mode == Mode::Preview; }

bool isUnanswered(const std::string& path) { return forPath(path).mode == Mode::Asking; }

bool isPreviewHash(const std::string& hash) {
  return read(BookContentId::stateDirNameForHash(hash)).mode == Mode::Preview;
}

void prepareToOpen(const std::string& path) {
  if (!FsHelpers::hasEpubExtension(path) || !BOOKORBIT_STORE.hasCredentials() || !Storage.exists(path.c_str())) return;
  const auto& recents = RECENT_BOOKS.getBooks();
  if (std::any_of(recents.begin(), recents.end(), [&path](const RecentBook& book) { return book.path == path; })) {
    return;
  }
  if (forPath(path).mode != Mode::NotAsked) return;
  const std::string cachePath = Epub::resolveCachePathForFilePath(path, "/.crosspoint");
  EpubReaderUtils::Progress progress;
  if (EpubReaderUtils::loadProgress(path, cachePath, progress, "RCH")) return;
  Choice choice;
  choice.mode = Mode::Asking;
  // Marked finished from a list, or rated: read before, whatever the reader itself saw of it.
  choice.finishedBefore =
      BookReadingStats::peekCompleted(cachePath) || BookRatings::savedQuarters(BookContentId::contentHash(path)) > 0;
  if (write(BookContentId::bookStateDir(path), choice)) LOG_INF("RCH", "First open: %s", path.c_str());
}

void noteFinishedBefore(const std::string& path) {
  Choice choice = forPath(path);
  if (choice.mode != Mode::Asking || choice.finishedBefore) return;
  choice.finishedBefore = true;
  write(BookContentId::bookStateDir(path), choice);
}

bool pick(const std::string& path, const Mode mode) {
  const std::string stateDir = BookContentId::bookStateDir(path);
  const Choice before = read(stateDir);
  const Choice after = picked(before, mode);
  if (after == before) return true;
  if (!write(stateDir, after)) return false;
  // The book starts over from now: the end of the earlier read, still BookOrbit's position, is
  // the older save even when no page is turned here before the next sync.
  if (before.mode == Mode::Asking && before.finishedBefore) BookSaveTime::recordNow(stateDir);
  // A finished mark still waiting is older than this answer, and would undo it.
  if (after.pending) BookFinishedMarks::forget(path);
  LOG_INF("RCH", "%s: %s", path.c_str(),
          mode == Mode::Preview ? "just previewing" : (mode == Mode::Rereading ? "rereading" : "reading"));
  return true;
}

}  // namespace BookReadingChoice
