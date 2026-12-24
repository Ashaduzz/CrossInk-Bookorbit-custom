#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

// How the reader said a book is being read: asked when a book opens for the first time on this
// device, changed later from the reader menu (Reading Status). Reading and Rereading are sent to
// BookOrbit by the next sync (network/BookReadingChoiceSync.h). A book only being previewed is
// left out of everything: nothing about it goes to BookOrbit and its time counts nowhere.
//
// Kept in the book's state dir (BookContentId::bookStateDir) as reading_choice.bin, so it
// follows the book when it moves or is updated. No file: the book was opened before this was
// asked, or there is no BookOrbit account; it syncs as a book being read.
namespace BookReadingChoice {

enum class Mode : uint8_t {
  NotAsked = 0,  // no file
  Asking = 1,    // never opened here: the question shows until it is answered
  Reading = 2,
  Rereading = 3,
  Preview = 4,
};

struct Choice {
  Mode mode = Mode::NotAsked;
  bool pending = false;         // BookOrbit has not taken the status yet
  bool finishedBefore = false;  // while Asking: known as read already, so Rereading is offered first

  bool operator==(const Choice& other) const {
    return mode == other.mode && pending == other.pending && finishedBefore == other.finishedBefore;
  }
};

constexpr char FILE_NAME[] = "/reading_choice.bin";
constexpr uint32_t MAGIC = 0x31435242;  // "BRC1"
constexpr size_t SIZE = 8;              // magic, mode, flags, two reserved bytes
constexpr uint8_t FLAG_PENDING = 1 << 0;
constexpr uint8_t FLAG_FINISHED_BEFORE = 1 << 1;
// A server position from here on is a finished read, as BookOrbit itself takes it.
constexpr float FINISHED_PERCENTAGE = 0.98f;

inline void encode(const Choice& choice, uint8_t (&raw)[SIZE]) {
  memset(raw, 0, SIZE);
  memcpy(raw, &MAGIC, sizeof(MAGIC));
  raw[4] = static_cast<uint8_t>(choice.mode);
  raw[5] =
      static_cast<uint8_t>((choice.pending ? FLAG_PENDING : 0) | (choice.finishedBefore ? FLAG_FINISHED_BEFORE : 0));
}

// NotAsked for anything that is not a whole, known record.
inline Choice decode(const uint8_t* raw, const size_t length) {
  uint32_t magic = 0;
  if (length != SIZE) return {};
  memcpy(&magic, raw, sizeof(magic));
  if (magic != MAGIC || raw[4] == 0 || raw[4] > static_cast<uint8_t>(Mode::Preview)) return {};
  return {static_cast<Mode>(raw[4]), (raw[5] & FLAG_PENDING) != 0, (raw[5] & FLAG_FINISHED_BEFORE) != 0};
}

// The record after the user picked `mode`. Picking what already stands sends nothing again.
inline Choice picked(const Choice& before, const Mode mode) {
  const Mode standing = before.mode == Mode::NotAsked ? Mode::Reading : before.mode;
  if (mode == standing) return {mode, before.pending, false};
  return {mode, mode == Mode::Reading || mode == Mode::Rereading, false};
}

// What a sync still has to send for a book BookOrbit has as `serverStatus`: up to two statuses,
// in order. BookOrbit has no "rereading" to send: it makes one of a read book set to reading, so
// a book it never had as read is marked read first.
struct Steps {
  const char* first = nullptr;
  const char* second = nullptr;
};
inline Steps stepsFor(const Mode mode, const char* serverStatus) {
  const bool rereading = strcmp(serverStatus, "rereading") == 0;
  if (mode == Mode::Reading) {
    if (rereading || strcmp(serverStatus, "reading") == 0) return {};
    return {"reading", nullptr};
  }
  if (mode == Mode::Rereading) {
    if (rereading) return {};
    if (strcmp(serverStatus, "read") == 0) return {"reading", nullptr};
    return {"read", "reading"};
  }
  return {};
}

Choice read(const std::string& stateDir);
bool write(const std::string& stateDir, const Choice& choice);

// Without side effects: no directory is created for a book that has no record.
Choice forPath(const std::string& path);
bool isPreview(const std::string& path);
bool isPreviewHash(const std::string& hash);
// The question is up, or was left without an answer: the book must not sync yet, as it may
// turn out to be a preview.
bool isUnanswered(const std::string& path);

// Before the book at `path` opens, and before a sync on open can give it a position: a book
// never opened on this device gets an Asking record.
void prepareToOpen(const std::string& path);

// BookOrbit has the book as finished: Rereading is offered first. Only while Asking.
void noteFinishedBefore(const std::string& path);

// The user's answer for the book at `path`. False when it could not be saved.
bool pick(const std::string& path, Mode mode);

}  // namespace BookReadingChoice
