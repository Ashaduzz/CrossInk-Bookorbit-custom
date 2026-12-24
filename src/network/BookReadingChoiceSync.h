#pragma once

#include <string>

// Tells BookOrbit how a book is being read (util/BookReadingChoice.h).
namespace BookReadingChoiceSync {

// Sends the book's Reading or Rereading when BookOrbit has not taken it yet. Before the book's
// position, which BookOrbit reads in the light of the status. Wi-Fi must be up, with the caller's
// BookOrbitSyncClient::Session open. What does not get through waits for the next sync.
void send(const std::string& path, const std::string& documentHash);

}  // namespace BookReadingChoiceSync
