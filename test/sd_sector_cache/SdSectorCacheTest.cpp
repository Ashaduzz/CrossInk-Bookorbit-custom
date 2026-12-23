#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <random>
#include <vector>

#include "SdSectorCache.h"

namespace {
constexpr size_t SECTOR = SdSectorCache::SECTOR_BYTES;
constexpr uint32_t LINE = SdSectorCache::LINE_SECTORS;

// A card in memory, used through the cache the way the block device in SdSectorCacheHooks.cpp uses it.
class CachedCard {
 public:
  explicit CachedCard(const uint32_t sectors, const uint32_t lines = 16)
      : content(sectors * SECTOR), storage(SdSectorCache::storageBytes(lines) / sizeof(uint32_t)) {
    std::mt19937 random(1);
    std::generate(content.begin(), content.end(), [&] { return static_cast<uint8_t>(random()); });
    cache.attach(reinterpret_cast<uint8_t*>(storage.data()), lines);
  }

  static bool cardRead(void* self, const uint32_t sector, uint8_t* dst, const size_t count) {
    auto& card = *static_cast<CachedCard*>(self);
    card.commands++;
    if ((sector + count) * SECTOR > card.content.size()) return false;
    if (card.failNextRead) {
      card.failNextRead = false;
      memset(dst, 0xEE, SECTOR);  // a read that breaks off has written part of the buffer
      return false;
    }
    memcpy(dst, &card.content[sector * SECTOR], count * SECTOR);
    return true;
  }

  bool read(const uint32_t sector, uint8_t* dst, const size_t count) {
    return cache.read(sector, dst, count, cardRead, this) || cardRead(this, sector, dst, count);
  }

  bool matches(const uint32_t sector, const size_t count) {
    std::vector<uint8_t> got(count * SECTOR);
    return read(sector, got.data(), count) && memcmp(got.data(), &content[sector * SECTOR], got.size()) == 0;
  }

  void write(const uint32_t sector, const std::vector<uint8_t>& data) {
    std::copy(data.begin(), data.end(), content.begin() + sector * SECTOR);
    cache.written(sector, data.data(), data.size() / SECTOR, true);
  }

  std::vector<uint8_t> content;
  std::vector<uint32_t> storage;  // uint32_t: attach() needs 4-byte alignment
  SdSectorCache cache;
  int commands = 0;
  bool failNextRead = false;
};

TEST(SdSectorCache, NeighbouringSectorsTakeOneCardRead) {
  CachedCard card(64);
  for (uint32_t sector = 0; sector < LINE; sector++) EXPECT_TRUE(card.matches(sector, 1));
  EXPECT_EQ(card.commands, 1);
  EXPECT_TRUE(card.matches(LINE - 2, 4));  // over the edge of the line
  EXPECT_EQ(card.commands, 2);
}

TEST(SdSectorCache, LongReadsGoToTheCard) {
  CachedCard card(64);
  uint8_t buffer[LINE * SECTOR];
  EXPECT_FALSE(card.cache.read(0, buffer, LINE, CachedCard::cardRead, &card));
  EXPECT_EQ(card.commands, 0);
}

TEST(SdSectorCache, WithoutStorageEveryReadGoesToTheCard) {
  SdSectorCache cache;
  uint8_t buffer[SECTOR];
  EXPECT_FALSE(cache.read(0, buffer, 1, CachedCard::cardRead, nullptr));
  cache.written(0, buffer, 1, true);
}

TEST(SdSectorCache, ReadsBackWhatWasWritten) {
  CachedCard card(64);
  EXPECT_TRUE(card.matches(3, 1));
  card.write(3, std::vector<uint8_t>(SECTOR, 0x5A));
  EXPECT_TRUE(card.matches(3, 1));
  EXPECT_TRUE(card.matches(2, 3));
  EXPECT_EQ(card.commands, 1);
}

TEST(SdSectorCache, FailedWriteIsReadAgainFromTheCard) {
  CachedCard card(64);
  EXPECT_TRUE(card.matches(3, 1));
  // The card may hold the old bytes, the new ones or neither.
  std::fill_n(card.content.begin() + 3 * SECTOR, SECTOR, 0x77);
  const std::vector<uint8_t> meant(SECTOR, 0x11);
  card.cache.written(3, meant.data(), 1, false);
  EXPECT_TRUE(card.matches(3, 1));
}

TEST(SdSectorCache, FailedReadLeavesNothingBehind) {
  CachedCard card(64);
  uint8_t buffer[SECTOR];
  card.failNextRead = true;
  EXPECT_FALSE(card.cache.read(1, buffer, 1, CachedCard::cardRead, &card));
  EXPECT_TRUE(card.matches(0, 2));
}

TEST(SdSectorCache, LastSectorsOfACardThatEndsInsideALine) {
  CachedCard card(LINE * 4 + 3);
  EXPECT_TRUE(card.matches(LINE * 4, 1));
  EXPECT_TRUE(card.matches(LINE * 4 + 2, 1));
}

TEST(SdSectorCache, ClearForgetsTheCard) {
  CachedCard card(64);
  EXPECT_TRUE(card.matches(0, 1));
  std::fill(card.content.begin(), card.content.end(), 0x33);  // another card
  card.cache.clear();
  EXPECT_TRUE(card.matches(0, 1));
}

TEST(SdSectorCache, RandomReadsAndWritesMatchTheCard) {
  constexpr uint32_t SECTORS = 1000;  // eight times what the cache holds
  CachedCard card(SECTORS);
  std::mt19937 random(7);
  for (int step = 0; step < 20000; step++) {
    const size_t count = 1 + random() % (LINE + 2);
    const uint32_t sector = random() % (SECTORS - count);
    if (random() % 3 != 0) {
      card.failNextRead = random() % 50 == 0;
      std::vector<uint8_t> got(count * SECTOR);
      if (card.read(sector, got.data(), count)) {
        ASSERT_EQ(memcmp(got.data(), &card.content[sector * SECTOR], got.size()), 0) << "step " << step;
      }
      card.failNextRead = false;
    } else {
      card.write(sector, std::vector<uint8_t>(count * SECTOR, static_cast<uint8_t>(random())));
    }
  }
  EXPECT_GT(card.cache.hits(), 0u);
}
}  // namespace
