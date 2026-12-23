#include "SdSectorCache.h"

#if CROSSINK_SD_SECTOR_CACHE

#include <Logging.h>
#include <Memory.h>

namespace {
constexpr uint32_t CACHE_LINES = 256;  // 1 MB of the 8 MB PSRAM

SdSectorCache cache;
// Kept for the whole run: storage is in use from before the settings load until deep sleep.
HeapByteBuffer storage;
}  // namespace

extern "C" {
void sdSectorCacheReset() {
  if (cache.attached()) {
    cache.clear();
    return;
  }
  storage = makePsramByteBufferNoThrow(SdSectorCache::storageBytes(CACHE_LINES));
  if (!storage) {
    LOG_ERR("SDC", "No PSRAM for the SD read cache; reading the card directly");
    return;
  }
  cache.attach(storage.get(), CACHE_LINES);
}

bool sdSectorCacheRead(const uint32_t sector, uint8_t* dst, const size_t count,
                       bool (*cardRead)(void*, uint32_t, uint8_t*, size_t), void* card) {
  return cache.read(sector, dst, count, cardRead, card);
}

void sdSectorCacheWritten(const uint32_t sector, const uint8_t* src, const size_t count, const bool ok) {
  cache.written(sector, src, count, ok);
}
}

#endif  // CROSSINK_SD_SECTOR_CACHE
