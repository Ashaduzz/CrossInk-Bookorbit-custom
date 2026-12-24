#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "BookFinishedMarks.h"

namespace {

std::string hashOf(const size_t n) {
  char text[BookFinishedMarks::HASH_LENGTH + 1];
  snprintf(text, sizeof(text), "%032zx", n);
  return text;
}

TEST(BookFinishedMarks, NewestMarkReplacesTheWaitingOne) {
  const auto table = std::make_unique<BookFinishedMarks::Table>();
  ASSERT_TRUE(put(*table, hashOf(0xa), true));
  ASSERT_TRUE(put(*table, hashOf(0xb), true));
  ASSERT_TRUE(put(*table, "0000000000000000000000000000000A", false));
  ASSERT_EQ(table->header.count, 2);
  EXPECT_EQ(find(*table, hashOf(0xb).c_str()), 0);
  EXPECT_EQ(find(*table, hashOf(0xa).c_str()), 1);
  EXPECT_EQ(table->entries[1].finished, 0);
}

TEST(BookFinishedMarks, RefusesWhatIsNoHash) {
  const auto table = std::make_unique<BookFinishedMarks::Table>();
  EXPECT_FALSE(put(*table, "", true));
  EXPECT_FALSE(put(*table, "abc", true));
  EXPECT_EQ(table->header.count, 0);
}

TEST(BookFinishedMarks, FullTableDropsTheOldest) {
  const auto table = std::make_unique<BookFinishedMarks::Table>();
  for (size_t i = 0; i <= BookFinishedMarks::MAX_ENTRIES; ++i) ASSERT_TRUE(put(*table, hashOf(i), true));
  EXPECT_EQ(table->header.count, BookFinishedMarks::MAX_ENTRIES);
  EXPECT_EQ(find(*table, hashOf(0).c_str()), -1);
  EXPECT_EQ(find(*table, hashOf(1).c_str()), 0);
  EXPECT_EQ(find(*table, hashOf(BookFinishedMarks::MAX_ENTRIES).c_str()), BookFinishedMarks::MAX_ENTRIES - 1);
}

TEST(BookFinishedMarks, RemoveKeepsTheOrder) {
  const auto table = std::make_unique<BookFinishedMarks::Table>();
  for (size_t i = 0; i < 3; ++i) ASSERT_TRUE(put(*table, hashOf(i), i != 1));
  removeAt(*table, 1);
  removeAt(*table, 7);  // past the end: nothing
  ASSERT_EQ(table->header.count, 2);
  EXPECT_EQ(find(*table, hashOf(0).c_str()), 0);
  EXPECT_EQ(find(*table, hashOf(2).c_str()), 1);
}

}  // namespace
