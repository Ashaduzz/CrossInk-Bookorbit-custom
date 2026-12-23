#include "SdSectorCache.h"

#include <algorithm>
#include <cstring>

void SdSectorCache::attach(uint8_t* storage, const uint32_t lines) {
  data = storage;
  // Behind the lines, which are a multiple of 4 KB: as aligned as the storage.
  tags = reinterpret_cast<Tag*>(storage + lines * LINE_BYTES);
  lineCount = lines;
  setCount = lines / WAYS;
  clear();
}

void SdSectorCache::clear() {
  std::fill_n(tags, lineCount, Tag{NO_LINE, 0});
  clock = 0;
}

// Knuth's multiplicative hash: folders and files start on cluster boundaries, so their
// first lines share the low bits and would crowd into a few sets.
SdSectorCache::Tag* SdSectorCache::setOf(const uint32_t line) const {
  return tags + ((line * 2654435761U) >> 16) % setCount * WAYS;
}

SdSectorCache::Tag* SdSectorCache::find(const uint32_t line) const {
  Tag* const set = setOf(line);
  Tag* const end = set + WAYS;
  Tag* const tag = std::find_if(set, end, [line](const Tag& candidate) { return candidate.line == line; });
  return tag != end ? tag : nullptr;
}

bool SdSectorCache::read(uint32_t sector, uint8_t* dst, size_t count, const CardRead cardRead, void* card) {
  if (!attached() || count >= LINE_SECTORS) return false;
  while (count > 0) {
    const uint32_t line = sector / LINE_SECTORS;
    const uint32_t offset = sector % LINE_SECTORS;
    const size_t part = std::min<size_t>(count, LINE_SECTORS - offset);
    Tag* tag = find(line);
    if (tag != nullptr) {
      hitCount++;
    } else {
      missCount++;
      Tag* const set = setOf(line);
      tag = std::min_element(set, set + WAYS, [](const Tag& a, const Tag& b) { return a.lastUsed < b.lastUsed; });
      // Empty until the whole line is in: a failed read can leave part of it.
      *tag = Tag{NO_LINE, 0};
      if (!cardRead(card, line * LINE_SECTORS, dataOf(tag), LINE_SECTORS)) return false;
      tag->line = line;
    }
    if (++clock == 0)
      clear();  // wrapped: the ages mean nothing any more
    else
      tag->lastUsed = clock;
    memcpy(dst, dataOf(tag) + offset * SECTOR_BYTES, part * SECTOR_BYTES);
    sector += part;
    dst += part * SECTOR_BYTES;
    count -= part;
  }
  return true;
}

void SdSectorCache::written(uint32_t sector, const uint8_t* src, size_t count, const bool ok) {
  if (!attached()) return;
  while (count > 0) {
    const uint32_t offset = sector % LINE_SECTORS;
    const size_t part = std::min<size_t>(count, LINE_SECTORS - offset);
    if (Tag* const tag = find(sector / LINE_SECTORS)) {
      if (ok) {
        memcpy(dataOf(tag) + offset * SECTOR_BYTES, src, part * SECTOR_BYTES);
      } else {
        *tag = Tag{NO_LINE, 0};
      }
    }
    sector += part;
    src += part * SECTOR_BYTES;
    count -= part;
  }
}
