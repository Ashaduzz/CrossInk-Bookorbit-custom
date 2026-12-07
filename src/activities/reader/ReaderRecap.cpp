#include "ReaderRecap.h"

#include <Epub/Page.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "util/InPlaceFileWrite.h"

namespace ReaderRecap {
namespace {
constexpr char SEEN_FILE[] = "/recap_seen.bin";
constexpr char SLEEP_TEXT_FILE[] = "/sleep_text.bin";
// sleep_text.bin: spine index and page (int32 each, little-endian), then the text bytes.
constexpr size_t SLEEP_TEXT_HEADER = 2 * sizeof(int32_t);
// The most lines lastLines() keeps: a few is a reminder, more would crowd the card.
constexpr int MAX_LINES = 6;

bool isBlank(const char* word) {
  if (!word) return true;
  for (const char* p = word; *p != '\0'; ++p) {
    if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') return false;
  }
  return true;
}

// Paragraph indents are an em space glued to the first word (U+2003).
const char* skipIndent(const char* word) {
  const auto* p = reinterpret_cast<const unsigned char*>(word);
  return p[0] == 0xE2 && p[1] == 0x80 && p[2] == 0x83 ? word + 3 : word;
}
}  // namespace

bool alreadyShown(const std::string& stateDir, const int64_t savedAt) {
  if (stateDir.empty()) return false;
  const std::string path = stateDir + SEEN_FILE;
  if (!Storage.exists(path.c_str())) return false;
  FsFile file;
  if (!Storage.openFileForRead("RECAP", path, file)) return false;
  int64_t seen = 0;
  const bool read = file.read(reinterpret_cast<uint8_t*>(&seen), sizeof(seen)) == static_cast<int>(sizeof(seen));
  file.close();
  return read && seen == savedAt;
}

void markShown(const std::string& stateDir, const int64_t savedAt) {
  if (stateDir.empty()) return;
  const std::string path = stateDir + SEEN_FILE;
  if (!writeFileInPlace("RECAP", path.c_str(), reinterpret_cast<const uint8_t*>(&savedAt), sizeof(savedAt))) {
    LOG_ERR("RECAP", "Could not save %s", path.c_str());
  }
}

size_t lastLines(const Page& page, int lines, char* out, const size_t outSize) {
  if (!out || outSize == 0) return 0;
  out[0] = '\0';
  if (lines <= 0) return 0;
  if (lines > MAX_LINES) lines = MAX_LINES;

  // The last `lines` text lines, oldest first, without copying anything yet.
  const TextBlock* picked[MAX_LINES] = {};
  int count = 0;
  for (const auto& element : page.elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const auto& block = static_cast<const PageLine&>(*element).getBlock();
    if (!block || block->wordCount() == 0) continue;
    if (count == lines) {
      for (int i = 1; i < lines; ++i) picked[i - 1] = picked[i];
      --count;
    }
    picked[count++] = block.get();
  }

  size_t length = 0;
  bool joinNext = false;  // the previous line ended in an inserted hyphen
  for (int line = 0; line < count; ++line) {
    const TextBlock& block = *picked[line];
    for (uint16_t i = 0; i < block.wordCount(); ++i) {
      const char* word = skipIndent(block.wordText(i));
      if (isBlank(word)) continue;
      const size_t wordLength = strlen(word);
      const size_t separator = length > 0 && !joinNext ? 1 : 0;
      if (length + separator + wordLength >= outSize) return length;
      if (separator) out[length++] = ' ';
      memcpy(out + length, word, wordLength);
      length += wordLength;
      out[length] = '\0';
      joinNext = block.wordEndsWithInsertedHyphen(i);
    }
  }
  return length;
}

void saveSleepText(const std::string& cacheDir, const int spineIndex, const int page, const char* text) {
  if (cacheDir.empty()) return;
  // Header plus at most SLEEP_TEXT_MAX bytes of text: one small stack record (about
  // 330 bytes) written once per reader close, cheaper than a heap round trip.
  uint8_t record[SLEEP_TEXT_HEADER + SLEEP_TEXT_MAX];
  const int32_t place[2] = {spineIndex, page};
  memcpy(record, place, SLEEP_TEXT_HEADER);
  const size_t length = text ? strnlen(text, SLEEP_TEXT_MAX) : 0;
  if (length > 0) memcpy(record + SLEEP_TEXT_HEADER, text, length);
  const std::string path = cacheDir + SLEEP_TEXT_FILE;
  if (!writeFileInPlace("RECAP", path.c_str(), record, SLEEP_TEXT_HEADER + length)) {
    LOG_ERR("RECAP", "Could not save %s", path.c_str());
  }
}

std::string loadSleepText(const std::string& cacheDir, const int spineIndex, const int page) {
  if (cacheDir.empty()) return {};
  const std::string path = cacheDir + SLEEP_TEXT_FILE;
  if (!Storage.exists(path.c_str())) return {};
  FsFile file;
  if (!Storage.openFileForRead("RECAP", path, file)) return {};
  int32_t place[2] = {};
  std::string text;
  if (file.read(reinterpret_cast<uint8_t*>(place), SLEEP_TEXT_HEADER) == static_cast<int>(SLEEP_TEXT_HEADER) &&
      place[0] == spineIndex && place[1] == page) {
    const size_t size = file.fileSize();
    const size_t length = size > SLEEP_TEXT_HEADER ? std::min(size - SLEEP_TEXT_HEADER, SLEEP_TEXT_MAX) : 0;
    text.resize(length);
    if (length > 0 && file.read(reinterpret_cast<uint8_t*>(&text[0]), length) != static_cast<int>(length)) {
      text.clear();
    }
  }
  file.close();
  return text;
}

}  // namespace ReaderRecap
