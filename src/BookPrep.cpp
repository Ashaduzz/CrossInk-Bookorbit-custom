#include "BookPrep.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <string>

#include "BookOrbitDownloadIndex.h"
#include "BookOrbitNewBooks.h"
#include "CrossPointSettings.h"
#include "components/themes/bookorbit/BookOrbitHomeCovers.h"

namespace BookPrep {
namespace {
constexpr int NEW_BOOKS_TO_PREPARE = 5;
}  // namespace

HomeCoverSizes homeCoverSize(GfxRenderer& renderer) {
  HomeCoverSizes sizes;
  using CoverPlan = BookOrbitHomeStore::CoverPlan;
  // About 600 bytes, and the pages about 1 KB more inside forSync(): on the heap, beside
  // the reader or the sleep sync.
  const auto plan = makeUniqueNoThrow<CoverPlan>();
  if (!plan) {
    LOG_ERR("PREP", "Cannot allocate the Home cover plan (%u bytes)", static_cast<unsigned>(sizeof(CoverPlan)));
    return sizes;
  }
  const auto saved = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  BookOrbitHomeCovers::forSync(renderer, SETTINGS.shouldTrackReadingStats(), *plan);
  renderer.setOrientation(saved);
  // The sizes the pages draw a recent book at: the current book's tiles, then the rows.
  for (int i = 0; i < plan->count && sizes.count < HomeCoverSizes::MAX; i++) {
    const CoverPlan::Size& size = plan->sizes[static_cast<size_t>(i)];
    if (size.list == CoverPlan::List::Shelf || size.books == 0) continue;
    sizes.width[sizes.count] = size.width;
    sizes.height[sizes.count++] = size.height;
  }
  return sizes;
}

bool hasHomeCovers(const Epub& epub, const HomeCoverSizes& sizes) {
  for (int i = 0; i < sizes.count; i++) {
    if (!Storage.exists(epub.getAdaptiveThumbBmpPath(sizes.width[i], sizes.height[i]).c_str())) return false;
  }
  return true;
}

bool makeHomeCovers(const Epub& epub, GfxRenderer& renderer, const HomeCoverSizes& sizes) {
  if (!epub.hasDecodableCoverImage()) return false;
  const int fontId = SETTINGS.getReaderFontId();
  bool made = true;
  for (int i = 0; i < sizes.count; i++) {
    if (Storage.exists(epub.getAdaptiveThumbBmpPath(sizes.width[i], sizes.height[i]).c_str())) continue;
    made = epub.generateAdaptiveThumbBmp(sizes.width[i], sizes.height[i], &renderer, fontId) && made;
  }
  return made;
}

void prepareNewBooks(GfxRenderer& renderer, bool (*stop)()) {
  BookOrbitNewBooks::Entry entries[BookOrbitNewBooks::MAX_BOOKS];
  const int count = BookOrbitNewBooks::load(entries);
  if (count <= 0) return;
  const HomeCoverSizes sizes = homeCoverSize(renderer);
  const unsigned long startMs = millis();
  int prepared = 0;
  for (int i = 0; i < count && i < NEW_BOOKS_TO_PREPARE; i++) {
    if (stop && stop()) break;
    std::string path;
    if (!BookOrbitDownloadIndex::lookup(entries[i].id, path) || !FsHelpers::hasEpubExtension(path) ||
        !Storage.exists(path.c_str())) {
      continue;
    }
    Epub epub(path, "/.crosspoint");
    const bool cached = Storage.exists((epub.getCachePath() + "/book.bin").c_str());
    if (cached && hasHomeCovers(epub, sizes)) continue;
    // The reader's own open: book.bin, the CSS it reads, and the cumulative spine sizes.
    if (!epub.load(true, SETTINGS.embeddedStyle == 0, Epub::XLocationLoadMode::Skip, true)) {
      LOG_ERR("PREP", "Could not prepare %s", path.c_str());
      continue;
    }
    makeHomeCovers(epub, renderer, sizes);
    ++prepared;
  }
  LOG_INF("PREP", "Prepared %d new book(s) in %lu ms", prepared, millis() - startMs);
}

}  // namespace BookPrep
