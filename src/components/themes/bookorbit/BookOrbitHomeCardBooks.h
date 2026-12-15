#pragma once

#include <cstdint>
#include <string>

#include "activities/reader/ReadingStatsUtils.h"

/**
 * The books on the card as the BookOrbit Home's library tiles see them: which ones were
 * never opened (To-read pile, Pick for me), which were started and left alone for a month
 * (Gathering dust), and how far the series being read has got (Series progress).
 *
 * One pass over the Library's index finds them all. It reads the card's /.crosspoint folder
 * once for the books that have a cache, then only those books' progress files: a book with
 * no progress was never opened, and the progress file's modification time is when it was
 * last read. The result is saved in /.crosspoint/home_card_books.bin (docs/file-formats.md)
 * and reused until the day, the Library's index or the book last opened changes, so Home
 * pays for the pass about once a day. EPUBs only: the other formats keep no progress there.
 */
struct BookOrbitHomeCardBooks {
  static constexpr int kPile = 4;    // newest unopened books, for the pile's covers
  static constexpr int kDust = 5;    // the longest untouched first
  static constexpr int kSeries = 8;  // a window of the series around the book being read
  static constexpr int kDustDays = 30;

  enum class State : uint8_t { Unread = 0, Started = 1, Finished = 2 };

  struct Book {
    std::string path;
    std::string title;
    uint16_t days = 0;  // Gathering dust: days since it was last read
    State state = State::Unread;
    bool current = false;  // Series progress: the book being read
  };

  bool indexed = false;    // the Library's index could be read
  uint16_t unstarted = 0;  // every unopened EPUB, past the kPile listed
  uint16_t dusty = 0;      // every book gathering dust, past the kDust listed
  bool hasPick = false;
  Book pick;
  uint8_t pileCount = 0;
  Book pile[kPile];
  uint8_t dustCount = 0;
  Book dust[kDust];
  std::string series;  // empty: none of the recent books is in a series the index knows
  uint16_t seriesTotal = 0;
  uint16_t seriesRead = 0;
  uint16_t seriesFirst = 0;  // seriesBooks[0]'s place among the series' books on the card, from 0
  uint8_t seriesCount = 0;
  Book seriesBooks[kSeries];

  // Each listed book's stop arg: pick 0, the pile from kPileArg, dust from kDustArg, the
  // series from kSeriesArg.
  static constexpr int kPileArg = 1;
  static constexpr int kDustArg = kPileArg + kPile;
  static constexpr int kSeriesArg = kDustArg + kDust;
  const Book* bookForArg(int arg) const;

  // Fills this from the saved pass when it still holds, otherwise runs the pass and saves it.
  // today is invalid when the clock does not know the date: no Gathering dust then.
  void load(const ReadingStatsDate& today, bool hasToday);
};
