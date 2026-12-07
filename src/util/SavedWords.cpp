#include "SavedWords.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <OwnedFileSwap.h>
#include <common/FsApiConstants.h>
#include <strings.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>

namespace SavedWords {
namespace {
constexpr char kPath[] = "/.crosspoint/saved_words.txt";
// Our own records are at most word + book + time + definition and four separators.
constexpr size_t kLineMax = kWordSize + kBookSize + 12 + kDefinitionSize + 4;
constexpr size_t kChunk = 128;

std::mutex fileMutex;

// Copies `text` into `out` from `used`, a field of at most `limit` bytes: tabs and line ends
// become spaces (or kLineBreak, for the definition's own lines), and a UTF-8 sequence is never
// cut in half. Returns the new length.
size_t appendField(char* out, size_t used, const char* text, const size_t limit, const bool keepLines) {
  if (!text) return used;
  size_t written = 0;
  for (const char* p = text; *p && written < limit; ++p) {
    char c = *p;
    if (c == '\n') {
      c = keepLines ? kLineBreak : ' ';
    } else if (c == '\t' || c == '\r' || c == kLineBreak) {
      c = ' ';
    }
    out[used + written++] = c;
  }
  // Drop a trailing partial UTF-8 sequence.
  size_t end = used + written;
  size_t start = end;
  while (start > used && (static_cast<unsigned char>(out[start - 1]) & 0xC0) == 0x80) --start;
  if (start > used) {
    const auto lead = static_cast<unsigned char>(out[start - 1]);
    const size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (end - (start - 1) < need) end = start - 1;
  }
  return end;
}

// Calls `onLine(offset, line, length)` for every complete line of `file` (the last one only
// when it ends in a line feed). `line` is NUL-terminated; longer lines than kLineMax are skipped.
template <typename OnLine>
bool forEachLine(HalFile& file, char* line, OnLine onLine) {
  const size_t length = file.fileSize();
  uint8_t chunk[kChunk];
  size_t consumed = 0;
  size_t lineStart = 0;
  size_t lineLength = 0;
  bool tooLong = false;
  while (consumed < length) {
    const size_t want = std::min(kChunk, length - consumed);
    const int got = file.read(chunk, want);
    if (got != static_cast<int>(want)) return false;
    for (size_t i = 0; i < want; ++i) {
      const char c = static_cast<char>(chunk[i]);
      if (c == '\n') {
        if (!tooLong && lineLength > 0) {
          line[lineLength] = '\0';
          if (!onLine(static_cast<uint32_t>(lineStart), line, lineLength)) return true;
        }
        lineStart = consumed + i + 1;
        lineLength = 0;
        tooLong = false;
      } else if (lineLength < kLineMax) {
        line[lineLength++] = c;
      } else {
        tooLong = true;
      }
    }
    consumed += want;
  }
  return true;
}

// Splits a record's first three fields. False for a line that is not a record.
bool parseHead(const char* line, Entry& entry) {
  const char* wordEnd = strchr(line, '\t');
  if (!wordEnd || wordEnd == line) return false;
  const char* bookEnd = strchr(wordEnd + 1, '\t');
  if (!bookEnd) return false;
  const char* timeEnd = strchr(bookEnd + 1, '\t');
  if (!timeEnd) return false;
  snprintf(entry.word, sizeof(entry.word), "%.*s", static_cast<int>(wordEnd - line), line);
  snprintf(entry.book, sizeof(entry.book), "%.*s", static_cast<int>(bookEnd - wordEnd - 1), wordEnd + 1);
  entry.savedAt = static_cast<uint32_t>(strtoul(bookEnd + 1, nullptr, 10));
  return true;
}

// Rewrites the file through the swap path, keeping the lines from `keepFrom` on for which
// `keep(line)` holds.
template <typename Keep>
bool rewrite(const size_t keepFrom, char* line, Keep keep) {
  HalFile source;
  if (!Storage.openFileForRead("SW", kPath, source)) return false;
  const std::string temp = std::string(kPath) + ".tmp";
  HalFile output;
  if (!Storage.openFileForWrite("SW", temp.c_str(), output)) {
    source.close();
    return false;
  }
  bool written = true;
  const bool read = forEachLine(source, line, [&](const uint32_t offset, const char* text, const size_t length) {
    if (offset < keepFrom || !keep(text)) return true;
    written = output.write(reinterpret_cast<const uint8_t*>(text), length) == length &&
              output.write(static_cast<uint8_t>('\n')) == 1;
    return written;
  });
  const bool sourceClosed = source.close();
  const bool synced = read && written && output.sync();
  const bool outputClosed = output.close();
  if (!read || !written || !sourceClosed || !synced || !outputClosed || !OwnedFileSwap::publish(kPath, temp)) {
    LOG_ERR("SW", "Failed to rewrite %s", kPath);
    Storage.remove(temp.c_str());
    return false;
  }
  return true;
}

// Cuts the file back to its newest kKeepBytes of whole records.
void trimIfLarge(char* line) {
  HalFile file;
  if (!Storage.openFileForRead("SW", kPath, file)) return;
  const size_t length = file.fileSize();
  file.close();
  if (length <= kTrimAtBytes) return;
  // A line starting before the cut is dropped whole.
  if (rewrite(length - kKeepBytes, line, [](const char*) { return true; })) {
    LOG_INF("SW", "Trimmed saved words from %u bytes", static_cast<unsigned>(length));
  }
}
}  // namespace

bool add(const char* word, const char* book, const char* definition) {
  if (!word || word[0] == '\0') return false;
  auto line = makeUniqueNoThrow<char[]>(kLineMax + 1);
  if (!line) {
    LOG_ERR("SW", "OOM: saved word line");
    return false;
  }
  char* out = line.get();
  size_t used = appendField(out, 0, word, kWordSize - 1, false);
  out[used++] = '\t';
  used = appendField(out, used, book, kBookSize - 1, false);
  const time_t now = time(nullptr);
  const uint32_t savedAt =
      now >= 946684800 && static_cast<uint64_t>(now) <= UINT32_MAX ? static_cast<uint32_t>(now) : 0;
  used += static_cast<size_t>(snprintf(out + used, kLineMax - used, "\t%lu\t", static_cast<unsigned long>(savedAt)));
  used = appendField(out, used, definition, kDefinitionSize - 1, true);
  out[used++] = '\n';

  std::lock_guard<std::mutex> lock(fileMutex);
  if (!OwnedFileSwap::recover(kPath)) return false;
  // After a reset during an append the last line has no line feed: end it first, and the
  // readers skip it as a broken record.
  bool needsBreak = false;
  {
    HalFile existing;
    if (Storage.openFileForRead("SW", kPath, existing)) {
      const size_t length = existing.fileSize();
      needsBreak = length > 0 && existing.seek(length - 1) && existing.read() != '\n';
      existing.close();
    }
  }
  HalFile file = Storage.open(kPath, O_WRONLY | O_CREAT | O_AT_END);
  if (!file) {
    LOG_ERR("SW", "Failed to open %s for append", kPath);
    return false;
  }
  const bool ok = (!needsBreak || file.write(static_cast<uint8_t>('\n')) == 1) &&
                  file.write(reinterpret_cast<const uint8_t*>(out), used) == used;
  const bool synced = ok && file.sync();
  const bool closed = file.close();
  if (!ok || !synced || !closed) {
    LOG_ERR("SW", "Failed to save word %s", word);
    return false;
  }
  LOG_INF("SW", "Saved word %s", word);
  trimIfLarge(out);
  return true;
}

int load(Entry* out, const int capacity) {
  if (!out || capacity <= 0) return 0;
  auto line = makeUniqueNoThrow<char[]>(kLineMax + 1);
  if (!line) {
    LOG_ERR("SW", "OOM: saved word line");
    return 0;
  }
  std::lock_guard<std::mutex> lock(fileMutex);
  if (!OwnedFileSwap::recover(kPath)) return 0;
  HalFile file;
  if (!Storage.openFileForRead("SW", kPath, file)) return 0;

  // Oldest first while reading: a word seen again moves to the end, and past `capacity`
  // the oldest word drops off, so the array ends as the newest `capacity` words.
  int count = 0;
  const bool read = forEachLine(file, line.get(), [&](const uint32_t offset, const char* text, size_t) {
    Entry entry;
    if (!parseHead(text, entry)) return true;
    entry.offset = offset;
    int at = 0;
    while (at < count && strcasecmp(out[at].word, entry.word) != 0) ++at;
    if (at == count && count == capacity) at = 0;  // drop the oldest
    if (at < count) {
      memmove(&out[at], &out[at + 1], static_cast<size_t>(count - at - 1) * sizeof(Entry));
      --count;
    }
    out[count++] = entry;
    return true;
  });
  file.close();
  if (!read) {
    LOG_ERR("SW", "Failed to read %s", kPath);
    return 0;
  }
  // Newest first.
  for (int i = 0, j = count - 1; i < j; ++i, --j) std::swap(out[i], out[j]);
  return count;
}

bool readDefinition(const Entry& entry, char* out, const size_t outSize) {
  if (!out || outSize == 0) return false;
  out[0] = '\0';
  auto line = makeUniqueNoThrow<char[]>(kLineMax + 1);
  if (!line) {
    LOG_ERR("SW", "OOM: saved word line");
    return false;
  }
  std::lock_guard<std::mutex> lock(fileMutex);
  HalFile file;
  if (!Storage.openFileForRead("SW", kPath, file)) return false;
  const int got = file.seek(entry.offset) ? file.read(reinterpret_cast<uint8_t*>(line.get()), kLineMax) : -1;
  file.close();
  if (got <= 0) return false;
  line[static_cast<size_t>(got)] = '\0';
  char* end = strchr(line.get(), '\n');
  if (end) *end = '\0';
  Entry head;
  if (!parseHead(line.get(), head) || strcmp(head.word, entry.word) != 0) return false;
  const char* definition = strchr(strchr(strchr(line.get(), '\t') + 1, '\t') + 1, '\t') + 1;
  size_t i = 0;
  for (; definition[i] && i + 1 < outSize; ++i) out[i] = definition[i] == kLineBreak ? '\n' : definition[i];
  out[i] = '\0';
  return true;
}

bool remove(const char* word) {
  if (!word || word[0] == '\0') return false;
  auto line = makeUniqueNoThrow<char[]>(kLineMax + 1);
  if (!line) {
    LOG_ERR("SW", "OOM: saved word line");
    return false;
  }
  std::lock_guard<std::mutex> lock(fileMutex);
  if (!OwnedFileSwap::recover(kPath)) return false;
  return rewrite(0, line.get(), [word](const char* text) {
    Entry head;
    return parseHead(text, head) && strcasecmp(head.word, word) != 0;
  });
}
}  // namespace SavedWords
