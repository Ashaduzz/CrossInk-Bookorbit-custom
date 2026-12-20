#include "BookTextSearch.h"

#include <Logging.h>
#include <Utf8.h>
#include <XmlParserUtils.h>

#include <algorithm>
#include <cstring>

#include "Epub/htmlEntities.h"
#include "Epub/hyphenation/HyphenationCommon.h"

namespace booksearch {
namespace {

constexpr char ELLIPSIS[] = "\xE2\x80\xA6";
constexpr size_t ELLIPSIS_BYTES = sizeof(ELLIPSIS) - 1;

// Same list as ChapterHtmlSlimParser's SKIP_TAGS (+ template), so the visible offsets agree.
bool isSkippedElement(const char* name) {
  static constexpr const char* const SKIPPED[] = {"head", "style", "script", "title", "rp", "rt", "template"};
  for (const char* skipped : SKIPPED) {
    if (std::strcmp(name, skipped) == 0) return true;
  }
  return false;
}

// Elements whose edges separate words in the snippet even when the XHTML has no
// whitespace between them.
bool isBlockElement(const char* name) {
  static constexpr const char* const BLOCKS[] = {"p",  "div", "br", "li", "h1", "h2", "h3",         "h4",    "h5",
                                                 "h6", "tr",  "td", "th", "dt", "dd", "blockquote", "table", "hr"};
  for (const char* block : BLOCKS) {
    if (std::strcmp(name, block) == 0) return true;
  }
  return false;
}

bool isSpace(const uint32_t cp) {
  return cp <= 0x20 || cp == 0x85 || cp == 0xA0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 ||
         cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
}

// Zero-width characters and soft hyphens: invisible on the page.
bool isInvisible(const uint32_t cp) { return cp == 0xAD || (cp >= 0x200B && cp <= 0x200D) || cp == 0xFEFF; }

uint32_t toLowerGreek(const uint32_t cp) {
  if (cp >= 0x0391 && cp <= 0x03A9 && cp != 0x03A2) return cp + 0x20;
  if (cp == 0x03C2) return 0x03C3;  // final sigma
  return cp;
}

}  // namespace

size_t foldCodepoint(uint32_t cp, char* out) {
  if (isSpace(cp) || isInvisible(cp) || cp == '-' || cp == 0x2010 || cp == 0x2011) return 0;
  switch (cp) {
    case 0x2018:
    case 0x2019:
    case 0x201A:
    case 0x201B:
    case 0x2032:
    case 0x02BC:
      cp = '\'';
      break;
    case 0x201C:
    case 0x201D:
    case 0x201E:
    case 0x201F:
    case 0x2033:
      cp = '"';
      break;
    default:
      cp = toLowerGreek(toLowerCyrillic(toLowerLatin(cp)));
      break;
  }
  return static_cast<size_t>(utf8AppendCodepoint(out, cp) - out);
}

size_t foldText(const char* text, char* out, const size_t outSize) {
  if (!text || !out || outSize == 0) return 0;
  size_t length = 0;
  const auto* cursor = reinterpret_cast<const unsigned char*>(text);
  while (*cursor != '\0') {
    const uint32_t cp = utf8NextCodepoint(&cursor);
    if (cp == 0) break;
    char folded[4];
    const size_t bytes = foldCodepoint(cp, folded);
    if (length + bytes + 1 > outSize) {
      out[0] = '\0';
      return 0;
    }
    std::memcpy(out + length, folded, bytes);
    length += bytes;
  }
  out[length] = '\0';
  return length;
}

ChapterTextScanner::~ChapterTextScanner() { destroyXmlParser(parser_); }

void ChapterTextScanner::setTarget(const char* needle, const size_t needleLen, Match* matches,
                                   const uint16_t capacity) {
  needle_ = needle;
  needleLen_ = needleLen <= NEEDLE_MAX_BYTES ? needleLen : 0;
  matches_ = matches;
  capacity_ = capacity;
  count_ = 0;
  // Knuth-Morris-Pratt failure table: a match is found in one pass over the text, with
  // no backtracking over bytes that may already have left the stream.
  size_t k = 0;
  if (needleLen_ > 0) failure_[0] = 0;
  for (size_t i = 1; i < needleLen_; ++i) {
    while (k > 0 && needle_[i] != needle_[k]) k = failure_[k - 1];
    if (needle_[i] == needle_[k]) ++k;
    failure_[i] = static_cast<uint8_t>(k);
  }
}

bool ChapterTextScanner::beginChapter(const uint16_t spineIndex) {
  destroyXmlParser(parser_);
  spineIndex_ = spineIndex;
  depth_ = 0;
  skipDepth_ = INT_MAX;
  visibleOffset_ = 0;
  hasPendingCp_ = false;
  matched_ = 0;
  foldedPos_ = 0;
  contextHead_ = 0;
  contextLen_ = 0;
  lastWasSpace_ = true;
  spaceDue_ = false;
  pendingCount_ = 0;
  if (needleLen_ == 0 || !matches_) return false;
  parser_ = XML_ParserCreate(nullptr);
  if (!parser_) {
    LOG_ERR("SRCH", "Couldn't allocate the XML parser");
    return false;
  }
  XML_SetUserData(parser_, this);
  XML_SetDefaultHandlerExpand(parser_, onDefault);
  XML_SetElementHandler(parser_, onStart, onEnd);
  XML_SetCharacterDataHandler(parser_, onText);
  return true;
}

size_t ChapterTextScanner::write(const uint8_t* data, const size_t size) {
  if (!parser_ || size > INT_MAX) return 0;
  // A full list stops the stream once the last matches have their after-text.
  if (full() && pendingCount_ == 0) return 0;
  if (XML_Parse(parser_, reinterpret_cast<const char*>(data), static_cast<int>(size), XML_FALSE) == XML_STATUS_ERROR) {
    LOG_ERR("SRCH", "Spine %u: XML error '%s' at line %lu", static_cast<unsigned>(spineIndex_),
            XML_ErrorString(XML_GetErrorCode(parser_)), static_cast<unsigned long>(XML_GetCurrentLineNumber(parser_)));
    destroyXmlParser(parser_);
    finishAllPending();
    return 0;
  }
  return size;
}

bool ChapterTextScanner::endChapter() {
  bool ok = parser_ != nullptr;
  if (parser_ && !(full() && pendingCount_ == 0)) {
    ok = XML_Parse(parser_, "", 0, XML_TRUE) != XML_STATUS_ERROR;
  }
  flushPendingCp();
  finishAllPending();
  destroyXmlParser(parser_);
  return ok;
}

void XMLCALL ChapterTextScanner::onStart(void* user, const XML_Char* name, const XML_Char**) {
  auto* self = static_cast<ChapterTextScanner*>(user);
  if (self->skipDepth_ == INT_MAX && isSkippedElement(name)) self->skipDepth_ = self->depth_;
  if (isBlockElement(name)) self->blockEdge();
  ++self->depth_;
}

void XMLCALL ChapterTextScanner::onEnd(void* user, const XML_Char* name) {
  auto* self = static_cast<ChapterTextScanner*>(user);
  if (self->depth_ > 0) --self->depth_;
  if (self->depth_ == self->skipDepth_) self->skipDepth_ = INT_MAX;
  if (isBlockElement(name)) self->blockEdge();
}

void XMLCALL ChapterTextScanner::onText(void* user, const XML_Char* s, const int len) {
  if (len > 0) static_cast<ChapterTextScanner*>(user)->text(s, static_cast<size_t>(len));
}

void XMLCALL ChapterTextScanner::onDefault(void* user, const XML_Char* s, const int len) {
  // HTML entities that XHTML leaves undefined (&nbsp;), as ChapterHtmlSlimParser expands them.
  if (len < 3 || s[0] != '&' || s[len - 1] != ';') return;
  const char* value = lookupHtmlEntity(s, static_cast<size_t>(len));
  if (value) {
    onText(user, value, static_cast<int>(std::strlen(value)));
  } else {
    onText(user, s, len);
  }
}

void ChapterTextScanner::text(const char* s, const size_t len) {
  if (skipDepth_ < depth_) return;
  const auto* cursor = reinterpret_cast<const unsigned char*>(s);
  const auto* const end = cursor + len;
  while (cursor < end) {
    const uint32_t cp = utf8NextCodepoint(&cursor);
    const uint32_t offset = visibleOffset_++;
    if (hasPendingCp_) {
      const uint32_t composed = utf8ComposePair(pendingCp_, cp);
      if (composed) {
        pendingCp_ = composed;
        continue;
      }
      flushPendingCp();
    }
    pendingCp_ = cp;
    pendingOffset_ = offset;
    hasPendingCp_ = true;
  }
}

void ChapterTextScanner::blockEdge() {
  // The waiting character belongs before the edge's space.
  flushPendingCp();
  spaceDue_ = true;
}

void ChapterTextScanner::flushPendingCp() {
  if (!hasPendingCp_) return;
  hasPendingCp_ = false;
  emitCodepoint(pendingCp_, pendingOffset_);
}

void ChapterTextScanner::emitCodepoint(const uint32_t cp, const uint32_t offset) {
  emitDisplay(cp);
  if (full()) return;
  char folded[4];
  const size_t bytes = foldCodepoint(cp, folded);
  for (size_t i = 0; i < bytes; ++i) {
    const char byte = folded[i];
    startOffsets_[foldedPos_ % NEEDLE_MAX_BYTES] = offset;
    while (matched_ > 0 && needle_[matched_] != byte) matched_ = failure_[matched_ - 1];
    if (needle_[matched_] == byte) ++matched_;
    if (matched_ == needleLen_) {
      recordMatch();
      matched_ = 0;  // matches do not overlap
      if (full()) return;
    }
    ++foldedPos_;
  }
}

void ChapterTextScanner::emitDisplay(const uint32_t cp) {
  if (isSpace(cp)) {
    spaceDue_ = true;
    return;
  }
  if (isInvisible(cp)) return;
  if (spaceDue_ && !lastWasSpace_) appendDisplay(" ", 1);
  spaceDue_ = false;
  char bytes[4];
  appendDisplay(bytes, static_cast<size_t>(utf8AppendCodepoint(bytes, cp) - bytes));
  lastWasSpace_ = false;
}

void ChapterTextScanner::appendDisplay(const char* bytes, const size_t len) {
  for (size_t i = 0; i < len; ++i) {
    context_[contextHead_] = bytes[i];
    contextHead_ = (contextHead_ + 1) % CONTEXT_BYTES;
    if (contextLen_ < CONTEXT_BYTES) ++contextLen_;
  }
  for (uint8_t slot = 0; slot < pendingCount_;) {
    Pending& pending = pending_[slot];
    if (pending.length + len + ELLIPSIS_BYTES >= SNIPPET_BYTES) {
      finishPending(slot);  // shifts the later slots down
      continue;
    }
    char* snippet = matches_[pending.index].snippet;
    const size_t end = std::strlen(snippet);
    std::memcpy(snippet + end, bytes, len);
    snippet[end + len] = '\0';
    pending.length = static_cast<uint8_t>(pending.length + len);
    ++slot;
  }
}

void ChapterTextScanner::recordMatch() {
  Match& match = matches_[count_];
  match.spineIndex = spineIndex_;
  match.visibleOffset = startOffsets_[(foldedPos_ + 1 - needleLen_) % NEEDLE_MAX_BYTES];

  // Keep the match (about needleLen_ display bytes) and up to LEAD_BYTES before it, leaving
  // room for an ellipsis on each side and some text after the match.
  static constexpr size_t MAX_TAIL = SNIPPET_BYTES - 1 - 2 * ELLIPSIS_BYTES - 8;
  static_assert(MAX_TAIL <= CONTEXT_BYTES, "the context ring holds every snippet start");
  const size_t lead = needleLen_ + LEAD_BYTES <= MAX_TAIL ? LEAD_BYTES : MAX_TAIL - std::min(needleLen_, MAX_TAIL);
  const size_t tail = std::min(contextLen_, std::min(needleLen_ + LEAD_BYTES, MAX_TAIL));
  // Unroll the ring's last `tail` bytes, then start on a character (and, when cut, a word) boundary.
  char context[CONTEXT_BYTES];
  const size_t start = (contextHead_ + CONTEXT_BYTES - tail) % CONTEXT_BYTES;
  for (size_t i = 0; i < tail; ++i) context[i] = context_[(start + i) % CONTEXT_BYTES];
  size_t from = 0;
  const bool cut = tail < contextLen_;
  if (cut) {
    while (from < tail && (static_cast<uint8_t>(context[from]) & 0xC0) == 0x80) ++from;
    // Skip a partial word, but never past the lead into the match itself.
    for (size_t i = from; i < from + 12 && i < lead; ++i) {
      if (context[i] == ' ') {
        from = i + 1;
        break;
      }
    }
  }
  size_t length = 0;
  if (cut) {
    std::memcpy(match.snippet, ELLIPSIS, ELLIPSIS_BYTES);
    length = ELLIPSIS_BYTES;
  }
  std::memcpy(match.snippet + length, context + from, tail - from);
  length += tail - from;
  match.snippet[length] = '\0';

  if (pendingCount_ == MAX_PENDING) finishPending(0);
  pending_[pendingCount_++] = {count_, static_cast<uint8_t>(length)};
  ++count_;
}

void ChapterTextScanner::finishPending(const uint8_t slot) {
  char* snippet = matches_[pending_[slot].index].snippet;
  const size_t end = std::strlen(snippet);
  if (end + ELLIPSIS_BYTES < SNIPPET_BYTES) std::memcpy(snippet + end, ELLIPSIS, ELLIPSIS_BYTES + 1);
  for (uint8_t i = slot; i + 1 < pendingCount_; ++i) pending_[i] = pending_[i + 1];
  --pendingCount_;
}

void ChapterTextScanner::finishAllPending() {
  // The chapter ended: nothing more follows, so no ellipsis.
  pendingCount_ = 0;
}

}  // namespace booksearch
