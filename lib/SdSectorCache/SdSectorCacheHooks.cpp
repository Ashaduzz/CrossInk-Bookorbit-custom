#include "SdSectorCache.h"

#if CROSSINK_SD_SECTOR_CACHE

#include <Logging.h>
#include <Memory.h>
#include <SdFat.h>

namespace {
constexpr uint32_t CACHE_LINES = 256;  // 1 MB of the 8 MB PSRAM

// The card as SdFat sees it: the real block device behind the cache.
class CachedBlockDevice final : public FsBlockDeviceInterface {
 public:
  // False when the cache got no memory.
  bool wrap(FsBlockDeviceInterface* device) {
    card = device;
    if (cache.attached()) {
      cache.clear();  // another card, or this one after a computer wrote to it over USB
      return true;
    }
    storage = makePsramByteBufferNoThrow(SdSectorCache::storageBytes(CACHE_LINES));
    if (!storage) return false;
    cache.attach(storage.get(), CACHE_LINES);
    return true;
  }

  void end() override { card->end(); }
  bool isBusy() override { return card->isBusy(); }
  Sector_t sectorCount() override { return card->sectorCount(); }
  bool syncDevice() override { return card->syncDevice(); }

  bool readSector(const Sector_t sector, uint8_t* dst) override { return readSectors(sector, dst, 1); }
  bool readSectors(const Sector_t sector, uint8_t* dst, const size_t ns) override {
    return cache.read(sector, dst, ns, readCard, card) || card->readSectors(sector, dst, ns);
  }

  bool writeSector(const Sector_t sector, const uint8_t* src) override {
    const bool ok = card->writeSector(sector, src);
    cache.written(sector, src, 1, ok);
    return ok;
  }
  bool writeSectors(const Sector_t sector, const uint8_t* src, const size_t ns) override {
    const bool ok = card->writeSectors(sector, src, ns);
    // Dropped rather than refreshed: long writes are file data, read back rarely.
    cache.written(sector, src, ns, false);
    return ok;
  }

 private:
  static bool readCard(void* device, const uint32_t sector, uint8_t* dst, const size_t count) {
    return static_cast<FsBlockDeviceInterface*>(device)->readSectors(sector, dst, count);
  }

  FsBlockDeviceInterface* card = nullptr;
  SdSectorCache cache;
  // Kept for the whole run: storage is in use from before the settings load until deep sleep.
  HeapByteBuffer storage;
};

CachedBlockDevice cachedCard;
}  // namespace

FsBlockDeviceInterface* sdSectorCacheDevice(FsBlockDeviceInterface* device) {
  if (cachedCard.wrap(device)) return &cachedCard;
  LOG_ERR("SDC", "No PSRAM for the SD read cache; reading the card directly");
  return device;
}

#endif  // CROSSINK_SD_SECTOR_CACHE
