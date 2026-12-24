#include "BookReadingChoiceSync.h"

#include <BookOrbitSyncClient.h>
#include <Logging.h>

#include "BookOrbitDownloadIndex.h"
#include "CrossPointSettings.h"
#include "network/BookOrbitCatalogClient.h"
#include "util/BookContentId.h"
#include "util/BookReadingChoice.h"

namespace BookReadingChoiceSync {
namespace {

int64_t bookIdFor(const std::string& path, const std::string& documentHash) {
  int64_t bookId = 0;
  if (BookOrbitDownloadIndex::bookIdForPath(path, bookId) && bookId != 0) return bookId;
  bookId = 0;
  // A bare hash stays out of BookOrbit's "Books to Review".
  const BookOrbitSyncClient::MatchQuery query{documentHash.c_str(), nullptr, nullptr};
  char libraryVersion[BookOrbitSyncClient::LIBRARY_VERSION_SIZE] = {};
  BookOrbitSyncClient::matchCheck(
      SETTINGS.getEffectiveDeviceName(), &query, 1,
      [](const char*, const int64_t matchedBookId, int64_t, void* context) {
        *static_cast<int64_t*>(context) = matchedBookId;
      },
      &bookId, libraryVersion);
  return bookId;
}

bool sendStatus(const int64_t bookId, const char* status) {
  if (status == nullptr) return true;
  const auto error = BookOrbitSyncClient::setReadStatus(bookId, status);
  if (error == BookOrbitSyncClient::OK) return true;
  LOG_ERR("RCH", "Book %lld not set to %s (err=%d, http=%d); it waits for the next sync",
          static_cast<long long>(bookId), status, static_cast<int>(error), BookOrbitSyncClient::lastHttpCode);
  return false;
}

}  // namespace

void send(const std::string& path, const std::string& documentHash) {
  BookReadingChoice::Choice choice = BookReadingChoice::forPath(path);
  if (!choice.pending) return;
  const int64_t bookId = bookIdFor(path, documentHash);
  if (bookId == 0) {
    LOG_INF("RCH", "Reading status of %s waits: BookOrbit did not name the book", path.c_str());
    return;
  }
  // What BookOrbit has first: a reread it already knows of must not count as another finish.
  std::string serverStatus;
  {
    BookOrbitBookDetail detail;
    if (!BookOrbitCatalogClient::fetchBookDetail(bookId, detail)) {
      LOG_INF("RCH", "Reading status of book %lld waits: its status there was not read",
              static_cast<long long>(bookId));
      return;
    }
    serverStatus = std::move(detail.readStatus);
  }
  const auto steps = BookReadingChoice::stepsFor(choice.mode, serverStatus.c_str());
  if (!sendStatus(bookId, steps.first) || !sendStatus(bookId, steps.second)) return;
  choice.pending = false;
  BookReadingChoice::write(BookContentId::bookStateDir(path), choice);
  LOG_INF("RCH", "Reading status sent: book %lld, %s (it was %s)", static_cast<long long>(bookId),
          choice.mode == BookReadingChoice::Mode::Rereading ? "rereading" : "reading",
          serverStatus.empty() ? "not set" : serverStatus.c_str());
}

}  // namespace BookReadingChoiceSync
