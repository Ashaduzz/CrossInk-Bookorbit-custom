#pragma once

#include <strings.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

// Books marked finished (or unfinished) by hand, on their way to BookOrbit. BookOrbit turns a
// book to Read by itself only from the progress it receives (98% by default), so a book marked
// finished before that stayed "Reading" there. Each mark is saved on the card at once and sent
// (PUT /plugin/catalog/books/:bookId/read-status) straight away when Wi-Fi is on, otherwise by
// the next BookOrbit sync.
//
// /.crosspoint/finished_marks.bin holds only the marks BookOrbit has not taken yet: a FileHeader
// and one Entry per book, the newest last. hash is the book's KOReader partial MD5, the identity
// BookOrbit matches, so a mark outlives the book being moved to /Read/ or deleted.
namespace BookFinishedMarks {

constexpr char PATH[] = "/.crosspoint/finished_marks.bin";
constexpr uint32_t MAGIC = 0x314D4642;  // "BFM1"
constexpr size_t HASH_LENGTH = 32;
// Far more than one sync leaves waiting: room for the finished books of a whole card, which
// queueEarlierMarks() adds once (~17 KB, on the heap only for the length of a call).
constexpr size_t MAX_ENTRIES = 512;

struct Entry {
  char hash[HASH_LENGTH];  // not terminated
  uint8_t finished;        // 1: finished, 0: back to unfinished
};
static_assert(sizeof(Entry) == HASH_LENGTH + 1, "finished_marks.bin entries are 33 bytes");

struct FileHeader {
  uint32_t magic = MAGIC;
  uint16_t count = 0;
  uint8_t earlierQueued = 0;  // 1 once queueEarlierMarks() went through the card
  uint8_t reserved = 0;
};
static_assert(sizeof(FileHeader) == 8, "finished_marks.bin starts with 8 bytes");

struct Table {
  FileHeader header;
  Entry entries[MAX_ENTRIES] = {};
};

// The entry for `hash`, or -1. Hashes compare without case.
inline int find(const Table& table, const char* hash) {
  for (size_t i = 0; i < table.header.count; ++i) {
    if (strncasecmp(table.entries[i].hash, hash, HASH_LENGTH) == 0) return static_cast<int>(i);
  }
  return -1;
}

inline void removeAt(Table& table, const size_t index) {
  if (index >= table.header.count) return;
  --table.header.count;
  memmove(&table.entries[index], &table.entries[index + 1], (table.header.count - index) * sizeof(Entry));
}

// The book's newest mark, replacing one still waiting. A full table drops its oldest mark.
// False when `hash` is no hash.
inline bool put(Table& table, const std::string& hash, const bool finished) {
  if (hash.size() != HASH_LENGTH) return false;
  const int existing = find(table, hash.c_str());
  if (existing >= 0) removeAt(table, static_cast<size_t>(existing));
  if (table.header.count >= MAX_ENTRIES) removeAt(table, 0);
  Entry& entry = table.entries[table.header.count++];
  memcpy(entry.hash, hash.data(), HASH_LENGTH);
  entry.finished = finished ? 1 : 0;
  return true;
}

// Saves the mark the user just gave the book at `path`, and sends it when Wi-Fi is on. Does
// nothing for a book that is not an EPUB, that is only being previewed (BookReadingChoice), or
// without a BookOrbit account.
void record(const std::string& path, bool finished);

// Drops the book's waiting mark: a newer answer about how it is being read replaces it.
void forget(const std::string& path);

// Once per card, offline: queues the books already finished here before marks were sent. Needs
// the Library index; tried again by the next sync until it went through all of it. True when it
// left marks to send.
bool queueEarlierMarks(bool (*stop)());

// Sends the waiting marks. Wi-Fi must be up, with the caller's BookOrbitSyncClient::Session open
// so the requests share one connection. What does not get through waits for the next sync.
void sendPending(bool (*stop)());

}  // namespace BookFinishedMarks
