#pragma once

#include <cstdint>
#include <string>

/**
 * The series being read, as BookOrbit lists it, for the BookOrbit Home's Next in series and
 * Series progress tiles: every book of it, on the card or not, and the ones this account has
 * read. The card alone only knows the books downloaded so far, which tells Joy "0 of 1" for
 * the second book of a trilogy.
 *
 * The sleep sync and Home's refresh fetch it (one catalog listing, sorted by series) for the
 * first of the recent books in a series, only while a Home page shows one of those tiles, and
 * keep it in /.crosspoint/home_series.bin (docs/file-formats.md). Home reads it back, marks
 * the book being read and looks up which books are on the card in the Library index.
 */
struct BookOrbitHomeSeries {
  // A longer series keeps its count and a window of its titles around the book being read.
  // About 1.4 KB with the model while Home shows (16 books of three short strings each).
  static constexpr int kBooks = 16;

  struct Book {
    int64_t id = 0;  // BookOrbit's book id, to download it
    std::string title;
    std::string number;     // as BookOrbit lists it ("3", "2.5"); may be empty
    uint32_t position = 0;  // number as library::parseSeriesPosition reads it
    bool finished = false;
    std::string path;  // the copy on the card; empty when the Library index knows none
  };

  bool valid = false;
  std::string name;
  uint16_t total = 0;     // every book BookOrbit lists in it
  uint16_t finished = 0;  // those this account has read
  uint16_t first = 0;     // books[0]'s place in the whole series, from 0
  uint8_t count = 0;
  Book books[kBooks];   // in the series' order, a window of it around the book being read
  int8_t current = -1;  // the book being read, by its number; -1 when the list lacks it
  int8_t next = -1;     // the first book after it; -1 at the end of the series

  // Reads the saved list when it is the series of one of the first recent books, and marks
  // the most recent of them as the one being read. False (and valid false) otherwise.
  bool load();

  // Fetches the series of the first recent book in one and saves it. Needs Wi-Fi up. A
  // failure keeps the saved list; a recent list in no series removes it.
  static bool refresh();
};
