#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

class BookOrbitSyncReporter;

namespace BookOrbitStatsUpload {

/**
 * Uploads the reading-session events the reader queued for this book (see
 * BookOrbitStatsQueue) on the sync's open session, one batch per request, and clears the
 * queue once all of it is accepted. Upload-only: BookOrbit has no stats download API, so
 * stats flow CrossInk -> BookOrbit.
 *
 * Returns how many events the server accepted this sync, reported in the sweep record
 * that closes the sync (see BookOrbitSyncClient::completeSweep).
 */
size_t uploadQueued(const std::string& epubPath, const std::string& documentHash, BookOrbitSyncReporter& reporter);

/**
 * Closes a book's exchange with the sweep record (see BookOrbitSyncClient::completeSweep).
 * Recorded before any progress push: the push is what triggers the server's session
 * estimation, and a sweep already on file is what suppresses it (and retires the duplicate
 * estimates earlier syncs may have left). A failure never fails the sync: the next one records
 * another, and the server's sweep window spans many syncs.
 */
void recordSweep(bool documentMatched, size_t statsAccepted, uint16_t highlightsSent);

}  // namespace BookOrbitStatsUpload
