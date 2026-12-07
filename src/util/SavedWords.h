#pragma once

#include <cstddef>
#include <cstdint>

// Words the dictionary found while reading, each saved with the start of its definition, the
// book's title and the time, for My Words and the Home's Words looked up widget. Unlike
// LookupHistory (one file per book, words only) this is one file for the whole card, so a saved
// definition reads back without the dictionary.
//
// /.crosspoint/saved_words.txt, one record a line, oldest first:
//   word TAB book title TAB unix time (0: no clock) TAB definition LF
// Tabs and line ends inside a field are written as spaces, except the definition's own line
// breaks, which are written as US (0x1F). A word looked up again is appended again: readers keep
// its newest record. Appending keeps a lookup's SD write small; past kTrimAtBytes the file is
// cut back to its newest kKeepBytes of whole records.
namespace SavedWords {
constexpr int kMaxWords = 300;  // My Words lists at most this many, newest first
constexpr size_t kWordSize = 48;
constexpr size_t kBookSize = 48;
constexpr size_t kDefinitionSize = 512;  // the saved start of a definition, NUL included
constexpr size_t kTrimAtBytes = 256 * 1024;
constexpr size_t kKeepBytes = 128 * 1024;
constexpr char kLineBreak = '\x1f';

struct Entry {
  char word[kWordSize] = {};
  char book[kBookSize] = {};
  uint32_t savedAt = 0;  // UTC seconds; 0 when the clock was not set
  uint32_t offset = 0;   // where the record's line starts, for readDefinition()
};

// Appends a record. The definition's '\n' are kept as line breaks.
bool add(const char* word, const char* book, const char* definition);

// The newest record of each of the newest `capacity` words, newest first. Words compare
// without ASCII case. Returns how many were written to `out`.
int load(Entry* out, int capacity);

// The saved definition of `entry`, with its line breaks as '\n'. False when the file changed
// under the entry (it was trimmed or a word was removed since load()).
bool readDefinition(const Entry& entry, char* out, size_t outSize);

// Removes every record of `word`.
bool remove(const char* word);
}  // namespace SavedWords
