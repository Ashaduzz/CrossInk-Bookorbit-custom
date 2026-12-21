#include <Epub/search/BookTextSearch.h>
#include <gtest/gtest.h>

#include <array>
#include <cstring>
#include <string>

namespace {

using booksearch::ChapterTextScanner;
using booksearch::Match;

struct Search {
  std::array<char, booksearch::NEEDLE_MAX_BYTES + 1> needle{};
  std::array<Match, 8> matches{};
  ChapterTextScanner scanner;
  uint16_t count = 0;
  bool parsed = false;

  Search(const char* query, const std::string& xhtml, const uint16_t capacity = 8, const size_t chunk = 7) {
    const size_t length = booksearch::foldText(query, needle.data(), needle.size());
    scanner.setTarget(needle.data(), length, matches.data(), capacity);
    if (!scanner.beginChapter(3)) return;
    // Small chunks: words, entities and multi-byte characters straddle write() calls.
    for (size_t at = 0; at < xhtml.size(); at += chunk) {
      const size_t n = std::min(chunk, xhtml.size() - at);
      if (scanner.write(reinterpret_cast<const uint8_t*>(xhtml.data() + at), n) != n) break;
    }
    parsed = scanner.endChapter();
    count = scanner.count();
  }
};

std::string page(const std::string& body) {
  return "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<!DOCTYPE html PUBLIC \"-//W3C//DTD XHTML 1.1//EN\" "
         "\"http://www.w3.org/TR/xhtml11/DTD/xhtml11.dtd\">\n<html "
         "xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>Ignored needle</title><style>p{}</style></head><body>" +
         body + "</body></html>";
}

TEST(BookTextSearchFold, FoldsCaseQuotesSpacesAndHyphens) {
  char out[64];
  EXPECT_EQ(booksearch::foldText("Don\xE2\x80\x99t  Stop-Now", out, sizeof(out)), std::strlen("don'tstopnow"));
  EXPECT_STREQ(out, "don'tstopnow");
  booksearch::foldText("\xC3\x89T\xC3\x89", out, sizeof(out));         // ÉTÉ
  EXPECT_STREQ(out, "\xC3\xA9t\xC3\xA9");                              // été: accents stay
  booksearch::foldText("\xD0\x9C\xD0\x98\xD0\xA0", out, sizeof(out));  // МИР
  EXPECT_STREQ(out, "\xD0\xBC\xD0\xB8\xD1\x80");
  EXPECT_EQ(booksearch::foldText("  - ", out, sizeof(out)), 0u);
  EXPECT_EQ(booksearch::foldText("abcdef", out, 4), 0u);  // does not fit
}

TEST(BookTextSearchScan, FindsEveryMatchWithItsOffsetAndSnippet) {
  Search search("needle", page("<p>A Needle here.</p>\n<p>Another needle.</p>"));
  ASSERT_TRUE(search.parsed);
  ASSERT_EQ(search.count, 2u);
  EXPECT_EQ(search.matches[0].spineIndex, 3u);
  // The <head> text is skipped, so the first visible character is the body's "A".
  EXPECT_EQ(search.matches[0].visibleOffset, 2u);
  EXPECT_STREQ(search.matches[0].snippet, "A Needle here. Another needle.");
  // A snippet starts a short way before its match, so the match shows in a results row.
  EXPECT_STREQ(search.matches[1].snippet, "\xE2\x80\xA6here. Another needle.");
  // "A Needle here." is 14 codepoints, then "\n" between the paragraphs, then "Another ".
  EXPECT_EQ(search.matches[1].visibleOffset, 14u + 1u + 8u);
}

TEST(BookTextSearchScan, MatchesAcrossTagsEntitiesHyphensAndQuotes) {
  Search inline_("bizarre", page("<p>Bi<i>-</i>zarre</p>"));
  EXPECT_EQ(inline_.count, 1u);
  Search entity("don't stop", page("<p>Don&#8217;t&nbsp;stop</p>"));
  EXPECT_EQ(entity.count, 1u);
  EXPECT_STREQ(entity.matches[0].snippet, "Don\xE2\x80\x99t stop");
  // NFD in the file, NFC typed: the layout composes, so search does too.
  Search composed("caf\xC3\xA9", page("<p>Cafe\xCC\x81 au lait</p>"));
  EXPECT_EQ(composed.count, 1u);
  Search accents("cafe", page("<p>Caf\xC3\xA9</p>"));
  EXPECT_EQ(accents.count, 0u);
}

TEST(BookTextSearchScan, LongContextIsCutAtAWordWithEllipses) {
  Search search("target", page("<p>one two three four five six seven eight nine ten eleven target twelve thirteen "
                               "fourteen fifteen sixteen seventeen eighteen nineteen twenty</p>"));
  ASSERT_EQ(search.count, 1u);
  const std::string snippet = search.matches[0].snippet;
  EXPECT_EQ(snippet.rfind("\xE2\x80\xA6", 0), 0u);
  EXPECT_EQ(snippet,
            "\xE2\x80\xA6nine ten eleven target twelve thirteen fourteen fifteen sixteen seventeen\xE2\x80\xA6");
  EXPECT_EQ(snippet.substr(snippet.size() - 3), "\xE2\x80\xA6");
  EXPECT_LT(snippet.size(), booksearch::SNIPPET_BYTES);
}

TEST(BookTextSearchScan, StopsAtCapacity) {
  std::string body;
  for (int i = 0; i < 20; ++i) body += "<p>word</p>";
  Search search("word", page(body), 5);
  EXPECT_EQ(search.count, 5u);
  EXPECT_TRUE(search.scanner.full());
}

TEST(BookTextSearchScan, KeepsMatchesBeforeBrokenXhtml) {
  Search search("word", page("<p>word</p><p>word <b>broken</p>"));
  EXPECT_FALSE(search.parsed);
  EXPECT_EQ(search.count, 2u);
}

}  // namespace
