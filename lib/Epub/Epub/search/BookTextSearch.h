#pragma once

#include <Print.h>
#include <expat.h>

#include <climits>
#include <cstddef>
#include <cstdint>

// This fork's Search Book: finds a typed word or phrase in a chapter's XHTML without
// laying it out. Text on both sides is folded the same way (foldCodepoint), so the
// reader can confirm a match on a laid-out page with the same rules:
//   - case is ignored (Latin, Greek, Cyrillic);
//   - curly quotes and apostrophes equal straight ones;
//   - spaces, soft hyphens and hyphens are dropped, so a word split over two lines
//     ("Bi-" "zarre") and the page's word boxes, which carry no spaces, still match;
//   - accents still count.
namespace booksearch {

constexpr size_t QUERY_MAX_BYTES = 64;   // the typed query, without terminator
constexpr size_t NEEDLE_MAX_BYTES = 96;  // its folded form, without terminator
constexpr size_t SNIPPET_BYTES = 80;     // context shown in the results list, with terminator
constexpr uint16_t MAX_MATCHES = 100;    // the results list stops here

// Writes the folded form of one codepoint to out (0-4 bytes) and returns the byte count.
// Whitespace, soft hyphens and hyphens fold to nothing.
size_t foldCodepoint(uint32_t cp, char* out);

// Folds a UTF-8 string into out (NUL-terminated). Returns the folded length, 0 when the
// text has nothing searchable or out is too small for it.
size_t foldText(const char* text, char* out, size_t outSize);

struct Match {
  uint16_t spineIndex = 0;
  // Codepoints of visible text before the match in its chapter, counted the way
  // ChapterHtmlSlimParser counts Section's visible text offsets.
  uint32_t visibleOffset = 0;
  char snippet[SNIPPET_BYTES] = {};
};

// Streams one chapter's XHTML (Print sink for Epub::readItemContentsToStream, or fed from
// the section HTML cache) and appends each match to a caller-owned array.
class ChapterTextScanner final : public Print {
 public:
  ChapterTextScanner() = default;
  ~ChapterTextScanner() override;
  ChapterTextScanner(const ChapterTextScanner&) = delete;
  ChapterTextScanner& operator=(const ChapterTextScanner&) = delete;

  // needle is folded (foldText) and stays owned by the caller, like matches.
  void setTarget(const char* needle, size_t needleLen, Match* matches, uint16_t capacity);
  bool beginChapter(uint16_t spineIndex);
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* data, size_t size) override;
  // Ends the chapter and frees its parser. False when the XHTML could not be parsed to the
  // end; the matches found before the error are kept.
  bool endChapter();

  uint16_t count() const { return count_; }
  bool full() const { return count_ >= capacity_; }

 private:
  static constexpr size_t CONTEXT_BYTES = 72;  // ring of recent text: the match and what precedes it
  // A results row shows about 40 characters, so a snippet starts only this far before its
  // match: the match stays in view, and the text after it fills the rest of the snippet.
  static constexpr size_t LEAD_BYTES = 20;
  static constexpr uint8_t MAX_PENDING = 6;  // matches still collecting their after-text

  XML_Parser parser_ = nullptr;
  const char* needle_ = nullptr;
  size_t needleLen_ = 0;
  uint8_t failure_[NEEDLE_MAX_BYTES] = {};  // KMP table
  Match* matches_ = nullptr;
  uint16_t capacity_ = 0;
  uint16_t count_ = 0;
  uint16_t spineIndex_ = 0;

  int depth_ = 0;
  int skipDepth_ = INT_MAX;
  uint32_t visibleOffset_ = 0;
  // Codepoint waiting for a combining mark (the layout stores NFC text).
  uint32_t pendingCp_ = 0;
  uint32_t pendingOffset_ = 0;
  bool hasPendingCp_ = false;

  size_t matched_ = 0;  // needle bytes matched so far
  uint32_t foldedPos_ = 0;
  uint32_t startOffsets_[NEEDLE_MAX_BYTES] = {};  // visible offset of each recent folded byte

  char context_[CONTEXT_BYTES] = {};  // ring of recent display text
  size_t contextHead_ = 0;
  size_t contextLen_ = 0;
  bool lastWasSpace_ = true;
  bool spaceDue_ = false;

  struct Pending {
    uint16_t index;
    uint8_t length;  // snippet bytes so far
  };
  Pending pending_[MAX_PENDING] = {};
  uint8_t pendingCount_ = 0;

  static void XMLCALL onStart(void* user, const XML_Char* name, const XML_Char** atts);
  static void XMLCALL onEnd(void* user, const XML_Char* name);
  static void XMLCALL onText(void* user, const XML_Char* s, int len);
  static void XMLCALL onDefault(void* user, const XML_Char* s, int len);

  void text(const char* s, size_t len);
  void blockEdge();
  void flushPendingCp();
  void emitCodepoint(uint32_t cp, uint32_t offset);
  void emitDisplay(uint32_t cp);
  void appendDisplay(const char* bytes, size_t len);
  void recordMatch();
  void finishPending(uint8_t slot);
  void finishAllPending();
};

}  // namespace booksearch
