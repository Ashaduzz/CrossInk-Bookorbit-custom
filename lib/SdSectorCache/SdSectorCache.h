#pragma once

#include <cstddef>
#include <cstdint>

// Read cache between SdFat and the SD card, for boards with PSRAM.
//
// SdFat keeps one sector. Opening a file walks its folders sector by sector, and each of
// those reads is a command of its own, whose answer takes the card longer than its 512
// bytes take to travel. This cache reads eight sectors with one command and keeps the last
// megabyte of them, so folder walks, small files and index lookups are mostly served from
// memory.
//
// It never holds data the card does not have: writes go to the card first and then refresh
// or drop the copy, a failed write drops it, and mounting the card again empties the cache.
// Calls come from SdFat under HalStorage's lock, like the card's own.
class SdSectorCache {
 public:
  static constexpr size_t SECTOR_BYTES = 512;
  static constexpr uint32_t LINE_SECTORS = 8;
  static constexpr size_t LINE_BYTES = SECTOR_BYTES * LINE_SECTORS;
  static constexpr uint32_t WAYS = 4;

  // Reads `count` sectors from the card itself.
  using CardRead = bool (*)(void* card, uint32_t sector, uint8_t* dst, size_t count);

  // Bytes of storage for `lines` lines; `lines` is a multiple of WAYS.
  static constexpr size_t storageBytes(const uint32_t lines) { return lines * (LINE_BYTES + sizeof(Tag)); }

  // Uses `storage` (4-byte aligned, storageBytes(lines) long, owned by the caller) from now on.
  void attach(uint8_t* storage, uint32_t lines);
  bool attached() const { return tags != nullptr; }
  void clear();

  // False when the sectors must be read from the card directly: no storage, a read as long
  // as a line, or a failed line read.
  bool read(uint32_t sector, uint8_t* dst, size_t count, CardRead cardRead, void* card);

  // After the card took a write (ok) or failed one.
  void written(uint32_t sector, const uint8_t* src, size_t count, bool ok);

  uint32_t hits() const { return hitCount; }
  uint32_t misses() const { return missCount; }

 private:
  struct Tag {
    uint32_t line;      // sector / LINE_SECTORS, or NO_LINE
    uint32_t lastUsed;  // larger is more recent
  };
  static constexpr uint32_t NO_LINE = UINT32_MAX;

  Tag* setOf(uint32_t line) const;
  Tag* find(uint32_t line) const;
  uint8_t* dataOf(const Tag* tag) const { return data + static_cast<size_t>(tag - tags) * LINE_BYTES; }

  uint8_t* data = nullptr;
  Tag* tags = nullptr;
  uint32_t lineCount = 0;
  uint32_t setCount = 0;
  uint32_t clock = 0;
  uint32_t hitCount = 0;
  uint32_t missCount = 0;
};

// `device` behind the cache, or `device` itself when there is no memory for one. The patched
// FsVolume::begin() (scripts/sdfat_patches/0003) mounts every card through it in builds that
// define CROSSINK_SD_SECTOR_CACHE.
class FsBlockDeviceInterface;
FsBlockDeviceInterface* sdSectorCacheDevice(FsBlockDeviceInterface* device);
