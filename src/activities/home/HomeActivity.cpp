#include "HomeActivity.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <MemoryBudget.h>
#include <Utf8.h>
#include <Xtc.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "../reader/BookReadingStats.h"
#include "../reader/BookStatsActivity.h"
#include "../reader/BookStatsTracking.h"
#include "../reader/EpubReaderUtils.h"
#include "BookOrbitCredentialStore.h"
#include "BookOrbitDownloadIndex.h"
#include "BookOrbitHomeStore.h"
#include "BookmarkStore.h"
#include "ClippingStore.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "FilenameFontSystem.h"
#include "GlobalActions.h"
#include "MappedInputManager.h"
#include "RecentBookProgress.h"
#include "RecentBooksStore.h"
#include "SavedItemsHomeActivity.h"
#include "SilentRestart.h"
#include "activities/browser/bookorbit/BookOrbitBackgroundDownloads.h"
#include "activities/browser/bookorbit/BookOrbitCatalogLink.h"
#include "components/UITheme.h"
#include "components/themes/bookorbit/BookOrbitHomeLayout.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"
#include "network/HomeWifi.h"

namespace {
constexpr unsigned long HOME_BOOK_SWAP_LONG_PRESS_MS = 1000;
constexpr int HOME_BOOK_SWAP_RECENT_COUNT = 2;

enum class HomeMenuAction {
  BrowseFiles,
  ContinueReading,
  Library,
  BookOrbitCatalog,
  Plugins,
  ReadingStats,
  Bookmarks,
  FileTransfer,
  Settings,
};

struct HomeMenuEntry {
  const char* label;
  UIIcon icon;
  HomeMenuAction action;
};

struct HomeMenuEntries {
  // Room for every entry the menu can hold, with headroom: Library, Browse Files, Plugins,
  // BookOrbit, Bookmarks/Clippings, Reading Stats, File Transfer and Settings. Overflow is
  // logged rather than silent, since Settings is pushed last and would be the one to vanish.
  static constexpr int kCapacity = 12;
  std::array<HomeMenuEntry, kCapacity> entries{};
  int count = 0;

  void push(const HomeMenuEntry& entry) {
    if (count >= kCapacity) {
      LOG_ERR("HOME", "Home menu is full (%d); dropping entry '%s'", kCapacity, entry.label ? entry.label : "");
      return;
    }
    entries[count++] = entry;
  }

  int size() const { return count; }

  const HomeMenuEntry& operator[](int index) const { return entries[index]; }
};

bool containsPoint(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

bool hasAnyBookStats(const BookReadingStats& stats) {
  return stats.sessionCount > 0 || stats.totalReadingSeconds > 0 || stats.totalPagesTurned > 0 || stats.isCompleted ||
         stats.startDate.isValid() || stats.finishedDate.isValid();
}

bool hasAnyGlobalStats(const GlobalReadingStats& stats) {
  return stats.totalSessions > 0 || stats.totalReadingSeconds > 0 || stats.totalPagesTurned > 0 ||
         stats.completedBooks > 0 || stats.displayLongestReadingStreak() > 0;
}

std::string getRecentBookCachePath(const RecentBook& book) {
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub::resolveCachePathForFilePath(book.path, "/.crosspoint");
  }
  if (FsHelpers::hasXtcExtension(book.path)) {
    return "/.crosspoint/xtc_" + std::to_string(std::hash<std::string>{}(book.path));
  }
  if (FsHelpers::hasTxtExtension(book.path) || FsHelpers::hasMarkdownExtension(book.path)) {
    return "/.crosspoint/txt_" + std::to_string(std::hash<std::string>{}(book.path));
  }
  return "";
}

BookReadingStats visibleRecentBookStats(const RecentBook& book, BookReadingStats stats) {
  const std::string cachePath = getRecentBookCachePath(book);
  if (!BookStatsTracking::isEnabled(cachePath)) {
    BookReadingStats paceOnly;
    paceOnly.setAverageForwardPageMillis(stats.averageForwardPageMillis());
    paceOnly.paceSampleCount = stats.paceSampleCount;
    paceOnly.estimatedTimeLeftSeconds = stats.estimatedTimeLeftSeconds;
    return paceOnly;
  }
  return stats;
}

BookReadingStats loadRecentBookStats(const RecentBook& book) {
  if (!FsHelpers::hasEpubExtension(book.path) && !FsHelpers::hasXtcExtension(book.path)) {
    return BookReadingStats{};
  }

  return visibleRecentBookStats(book, BookReadingStats::load(getRecentBookCachePath(book)));
}

float loadRecentBookProgress(const RecentBook& book) {
  return FsHelpers::hasEpubExtension(book.path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                : RecentBookProgress::loadPercent(book);
}

std::string loadEpubHighlightedChapterTitle(const RecentBook& book) {
  const std::string cachePath = getRecentBookCachePath(book);
  EpubReaderUtils::Progress progress;
  if (!EpubReaderUtils::loadProgressPath(cachePath + "/progress.bin", progress, "HOME")) {
    return {};
  }

  // This metadata owner contains several strings and file handles. Keep it off
  // the small activity stack, and never parse/index a book just to paint Home.
  auto metadata = makeUniqueNoThrow<BookMetadataCache>(cachePath);
  if (!metadata) {
    LOG_ERR("HOME", "Cannot allocate chapter metadata");
    return {};
  }
  if (!metadata->load() || progress.spineIndex >= metadata->getSpineCount()) return {};
  const int tocIndex = metadata->getSpineEntry(progress.spineIndex).tocIndex;
  if (tocIndex < 0 || tocIndex >= metadata->getTocCount()) return {};
  return metadata->getTocEntry(tocIndex).title;
}

void updateRecentBookCover(const RecentBook& book) {
  if (!RECENT_BOOKS.updateBook(book.path, book.title, book.author, book.coverBmpPath, book.coverState)) {
    LOG_ERR("HOME", "failed to update recent book metadata: %s", book.path.c_str());
  }
}

void markCoverMissing(RecentBook& book) {
  book.coverBmpPath.clear();
  book.coverState = RecentBook::CoverState::Missing;
  updateRecentBookCover(book);
}

bool hasThumbnailPlaceholder(const std::string& coverBmpPath) {
  return coverBmpPath.find("[WIDTH]") != std::string::npos || coverBmpPath.find("[HEIGHT]") != std::string::npos;
}

std::string getReusableCoverPath(const RecentBook& book) {
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, "/.crosspoint").getThumbBmpPath();
  }
  if (FsHelpers::hasXtcExtension(book.path)) {
    return Xtc(book.path, "/.crosspoint").getThumbBmpPath();
  }
  return book.coverBmpPath;
}

bool ensureReusableCoverPath(RecentBook& book) {
  if (book.coverState == RecentBook::CoverState::Missing || hasThumbnailPlaceholder(book.coverBmpPath)) {
    return false;
  }

  const std::string reusablePath = getReusableCoverPath(book);
  if (reusablePath.empty() || reusablePath == book.coverBmpPath) {
    return false;
  }

  book.coverBmpPath = reusablePath;
  updateRecentBookCover(book);
  return true;
}

const char* savedItemsLabel(bool hasBookmarks, bool hasClippings) {
  if (hasBookmarks && hasClippings) return tr(STR_BOOKMARKS_AND_CLIPPINGS);
  if (hasClippings) return tr(STR_CLIPPINGS);
  return tr(STR_BOOKMARKS);
}

HomeMenuEntries buildMinimalMenuItems(bool hasPlugins, bool hasReadingStats, bool hasBookmarks, bool hasClippings) {
  HomeMenuEntries items;
  // BookOrbit Home has no Browse or Settings hint to reach the rest, so its menu holds them too.
  items.push({tr(STR_LIBRARY), Library, HomeMenuAction::Library});
  items.push({tr(STR_BROWSE_FILES), Folder, HomeMenuAction::BrowseFiles});

  if (hasPlugins) {
    items.push({tr(STR_PLUGINS), UIIcon::Plugins, HomeMenuAction::Plugins});
  }
  if (BOOKORBIT_STORE.hasCredentials()) {
    // Its own icon: the menu's tiles show icons, and Library already has this one.
    items.push({tr(STR_BOOKORBIT), UIIcon::BookOrbit, HomeMenuAction::BookOrbitCatalog});
  }
  if (hasBookmarks || hasClippings) {
    items.push({savedItemsLabel(hasBookmarks, hasClippings), BookmarkIcon, HomeMenuAction::Bookmarks});
  }
  if (hasReadingStats) {
    items.push({tr(STR_READING_STATS), Chart, HomeMenuAction::ReadingStats});
  }

  items.push({tr(STR_FILE_TRANSFER), Transfer, HomeMenuAction::FileTransfer});
  items.push({tr(STR_SETTINGS_TITLE), Settings, HomeMenuAction::Settings});
  return items;
}

HomeMenuAction homeActionForInitialMenuItem(HomeMenuItem item) {
  switch (item) {
    case HomeMenuItem::FILE_BROWSER:
      return HomeMenuAction::BrowseFiles;
    case HomeMenuItem::LIBRARY:
      return HomeMenuAction::Library;
    case HomeMenuItem::BOOKORBIT_BROWSER:
      return HomeMenuAction::BookOrbitCatalog;
    case HomeMenuItem::PLUGINS:
      return HomeMenuAction::Plugins;
    case HomeMenuItem::FILE_TRANSFER:
      return HomeMenuAction::FileTransfer;
    case HomeMenuItem::SETTINGS_MENU:
      return HomeMenuAction::Settings;
    case HomeMenuItem::NONE:
    default:
      return HomeMenuAction::ContinueReading;
  }
}

// The entry Back from the screen an action opens returns to (see
// ActivityManager::setHomeMenuReturn); NONE for the entries that open over Home.
HomeMenuItem menuReturnForAction(const HomeMenuAction action) {
  switch (action) {
    case HomeMenuAction::BrowseFiles:
      return HomeMenuItem::FILE_BROWSER;
    case HomeMenuAction::Library:
      return HomeMenuItem::LIBRARY;
    case HomeMenuAction::BookOrbitCatalog:
      return HomeMenuItem::BOOKORBIT_BROWSER;
    case HomeMenuAction::Plugins:
      return HomeMenuItem::PLUGINS;
    case HomeMenuAction::FileTransfer:
      return HomeMenuItem::FILE_TRANSFER;
    case HomeMenuAction::Settings:
      return HomeMenuItem::SETTINGS_MENU;
    case HomeMenuAction::ReadingStats:
    case HomeMenuAction::Bookmarks:
    case HomeMenuAction::ContinueReading:
      return HomeMenuItem::NONE;
  }
  return HomeMenuItem::NONE;
}

int findMenuActionIndex(const HomeMenuEntries& items, HomeMenuAction action) {
  for (int i = 0; i < items.size(); ++i) {
    if (items[i].action == action) {
      return i;
    }
  }
  return -1;
}

// The Minimal and BookOrbit menu reopens on the entry last opened from it, in RAM only. A
// restart on the way back from that entry's screen keeps it through the Home menu return
// (ActivityManager::setHomeMenuReturn), which sets it again; any other restart starts it
// over on the first entry. That menu never holds Continue Reading, which stands for "none yet".
HomeMenuAction lastMinimalMenuAction = HomeMenuAction::ContinueReading;

// BookOrbit Home draws its own Home; should that UI fail to allocate, Home is the Minimal layout.
bool showMinimalHomeButtonHints(const MappedInputManager& mappedInput) { return !mappedInput.hasTouch(); }

bool isAnyFrontButtonPressed(const MappedInputManager& mappedInput) {
  return mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK) ||
         mappedInput.isFrontButtonPressed(HalGPIO::BTN_CONFIRM) ||
         mappedInput.isFrontButtonPressed(HalGPIO::BTN_LEFT) || mappedInput.isFrontButtonPressed(HalGPIO::BTN_RIGHT);
}

int minimalHomeNavCount(const bool hasCurrentBook) { return hasCurrentBook ? 4 : 3; }

std::string exactHomeCoverPath(const RecentBook& book, const Rect& coverRect) {
  if (book.coverBmpPath.empty()) {
    return {};
  }
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(coverRect.width, coverRect.height);
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, coverRect.width, coverRect.height, false);
}

int getVisibleRecentBookCount(const std::vector<RecentBook>& recentBooks) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return std::min(static_cast<int>(recentBooks.size()), metrics.homeRecentBooksCount);
}

}  // namespace

void HomeActivity::loadRecentBooks(int maxBooks) {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(std::min(static_cast<int>(books.size()), maxBooks));

  for (const RecentBook& storedBook : books) {
    // Limit to maximum number of recent books
    if (recentBooks.size() >= maxBooks) {
      break;
    }

    RecentBook book = storedBook;
    if (RecentBooksStore::isMissing(book)) {
      continue;
    }

    ensureReusableCoverPath(book);
    recentBooks.push_back(book);
  }
}

void HomeActivity::loadRecentCovers() {
  recentsLoading = true;
  bool showingLoading = false;
  Rect popupRect;
  // Every thumbnail generation path shows progress before its ZIP/image work.
  auto showLoadingProgress = [&](const int value) {
    if (!showingLoading) {
      showingLoading = true;
      // Thumbnail generation may need a 32 KB contiguous inflate buffer. The
      // Home cover snapshot is only a redraw cache, so release it before ZIP
      // work. Keep it when every thumbnail already exists: navigation can then
      // restore the cover from RAM instead of decoding it from SD again.
      if (coverBuffer) {
        freeCoverBuffer();
        coverRendered = false;
      }
      popupRect = GUI.drawPopup(renderer, tr(STR_LOADING));
    }
    GUI.fillPopupProgress(renderer, popupRect, std::clamp(value, 0, 100));  // refreshes the panel itself
  };

  const Rect homeCover = MinimalTheme::getHomeCoverRect(renderer);
  const size_t recentBookCount = recentBooks.size();
  const int progressIncrement = 90 / static_cast<int>(std::max<size_t>(1, recentBookCount));

  int progress = 0;
  for (size_t bookIdx = 0; bookIdx < recentBooks.size(); ++bookIdx) {
    RecentBook& book = recentBooks[bookIdx];
    if (!Storage.exists(book.path.c_str())) {
      progress++;
      continue;
    }
    ensureReusableCoverPath(book);
    // Never pass fully clipped bounds to converters: zero dimensions select
    // their default thumbnail size instead of the layout's image size.
    const bool supportsExactHomeThumb = FsHelpers::hasEpubExtension(book.path) || FsHelpers::hasXtcExtension(book.path);
    if (book.coverBmpPath.empty() || !supportsExactHomeThumb || homeCover.width <= 0 || homeCover.height <= 0) {
      progress++;
      continue;
    }
    const std::string coverPath = exactHomeCoverPath(book, homeCover);
    if (coverPath.empty() || !Storage.exists(coverPath.c_str())) {
      if (FsHelpers::hasEpubExtension(book.path)) {
        Epub epub(book.path, "/.crosspoint");
        showLoadingProgress(10 + progress * progressIncrement);
        if (!epub.load(true, true, Epub::XLocationLoadMode::Skip)) {
          LOG_ERR("HOME", "failed to load EPUB cache for thumb generation: %s", book.path.c_str());
          coverRendered = false;
          requestUpdate();
          progress++;
          continue;
        }
        if (!epub.generateAdaptiveThumbBmp(homeCover.width, homeCover.height, &renderer, SETTINGS.getReaderFontId()) &&
            !epub.hasCoverImage()) {
          markCoverMissing(book);
        }
        coverRendered = false;
        requestUpdate();
      } else {
        Xtc xtc(book.path, "/.crosspoint");
        if (xtc.load()) {
          showLoadingProgress(10 + progress * progressIncrement);
          xtc.generateThumbBmp(static_cast<uint16_t>(homeCover.width), static_cast<uint16_t>(homeCover.height));
          coverRendered = false;
          requestUpdate();
        }
      }
    }
    progress++;
  }

  recentsLoaded = true;
  recentsLoading = false;
}

void HomeActivity::onEnter() {
  {
    RenderLock lock(*this);
    filenameFontSystem.ensureLoaded(renderer);
  }

  Activity::onEnter();

  hasPlugins = SETTINGS.pluginsEnabled != 0;
  bookOrbitUi = makeUniqueNoThrow<BookOrbitHomeUi>(renderer, mappedInput);
  if (!bookOrbitUi) LOG_ERR("HOME", "Cannot allocate BookOrbit Home; using Minimal");

  // Check if any books have bookmarks (directory scan only, no file parsing)
  hasBookmarks = BookmarkStore::hasAnyBookmarks();
  hasClippings = ClippingStore::hasAnyClippings();

  selectorIndex = 0;
  minimalMenuOpen = false;
  minimalSuppressInitialFrontRelease = true;
  backPressSeen = false;
  minimalMenuIndex = 0;
  minimalHomeNavIndex = -1;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int recentBooksToLoad =
      bookOrbitUi ? BookOrbitHomeUi::MAX_BOOKS
                  : std::min(kMaxCachedBooks, std::max(metrics.homeRecentBooksCount, HOME_BOOK_SWAP_RECENT_COUNT));
  RECENT_BOOKS.ensureLoaded();
  loadRecentBooks(recentBooksToLoad);

  const auto selectInitialBook = [this, &metrics](const std::string& path) {
    if (path.empty()) {
      return false;
    }

    for (int i = 0; i < static_cast<int>(recentBooks.size()); ++i) {
      if (recentBooks[i].path == path) {
        if (metrics.homeRecentBooksCount == 1 && i > 0) {
          std::rotate(recentBooks.begin(), recentBooks.begin() + i, recentBooks.end());
          selectorIndex = 0;
        } else {
          selectorIndex = i;
        }
        return true;
      }
    }
    return false;
  };

  if (!selectInitialBook(initialBookPath)) {
    selectInitialBook(APP_STATE.openEpubPath);
  }

  globalStats = GlobalReadingStats::load();
  showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
  allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
  updateHighlightedBookContext(bookOrbitUi != nullptr);
  if (bookOrbitUi) beginBookOrbitUi();

  // Back from a screen opened from the menu: the menu again, on that entry; Back there goes
  // Home. Plugins also asks for its entry directly (goHome(PLUGINS)).
  HomeMenuItem reopenMenuOn = activityManager.takeHomeMenuReturn();
  if (reopenMenuOn == HomeMenuItem::NONE && initialMenuItem == HomeMenuItem::PLUGINS) {
    reopenMenuOn = HomeMenuItem::PLUGINS;
  }
  if (reopenMenuOn != HomeMenuItem::NONE) {
    const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
    const int menuIndex = findMenuActionIndex(menuItems, homeActionForInitialMenuItem(reopenMenuOn));
    if (menuIndex >= 0) {
      minimalMenuOpen = true;
      minimalMenuIndex = menuIndex;
      lastMinimalMenuAction = menuItems[menuIndex].action;
      LOG_INF("HOME", "Back to the menu on entry %d", menuIndex);
    }
  }

  requestUpdate();
}

int HomeActivity::getHighlightedBookIndex() const {
  if (recentBooks.empty()) {
    return -1;
  }

  const int visibleBookCount = getVisibleRecentBookCount();
  return std::clamp(selectorIndex, 0, visibleBookCount - 1);
}

int HomeActivity::getVisibleRecentBookCount() const { return ::getVisibleRecentBookCount(recentBooks); }

bool HomeActivity::canSwapHomeBook() const {
  return UITheme::getInstance().getMetrics().homeRecentBooksCount == 1 && recentBooks.size() > 1;
}

void HomeActivity::showNextRecentBookOnHome() {
  if (!canSwapHomeBook()) {
    return;
  }

  std::rotate(recentBooks.begin(), recentBooks.begin() + 1, recentBooks.end());
  selectorIndex = 0;
  updateHighlightedBookContext();
  invalidateCoverCache();
  requestUpdate();
}

std::string HomeActivity::getCurrentBookPath() const {
  const int idx = getHighlightedBookIndex();
  return idx >= 0 ? recentBooks[idx].path : std::string{};
}

std::string HomeActivity::getCurrentBookTitle() const {
  const int idx = getHighlightedBookIndex();
  return idx >= 0 ? recentBooks[idx].title : std::string{};
}

std::unique_ptr<Activity> HomeActivity::createFrontlightReadingStatsActivity() {
  const std::string path = APP_STATE.openEpubPath;
  const bool validEpub = FsHelpers::hasEpubExtension(path) && Storage.exists(path.c_str());
  std::string title = tr(STR_READING_STATS);
  float progress = -1.0f;
  if (validEpub) {
    const auto recent = std::find_if(recentBooks.begin(), recentBooks.end(),
                                     [&path](const RecentBook& book) { return book.path == path; });
    if (recent != recentBooks.end()) {
      title = recent->title;
      progress = RecentBookProgress::loadCachedEpubPercent(*recent);
    } else {
      const size_t slash = path.find_last_of('/');
      title = slash == std::string::npos ? path : path.substr(slash + 1);
    }
  }
  const std::string cachePath = validEpub ? Epub::cachePathForFilePath(path, "/.crosspoint") : std::string{};
  const bool showBookStats = validEpub && BookStatsTracking::isEnabled(cachePath);
  const BookReadingStats bookStats = showBookStats ? BookReadingStats::load(cachePath) : BookReadingStats{};
  if (!SETTINGS.shouldTrackReadingStats()) return {};
  if (!showBookStats) {
    title = tr(STR_READING_STATS);
    progress = -1.0f;
  }
  const GlobalReadingStats deviceStats = GlobalReadingStats::load();
  auto activity = GlobalReadingStats::hasSyncedStats()
                      ? makeUniqueNoThrow<BookStatsActivity>(
                            renderer, mappedInput, title, showBookStats ? cachePath : std::string{}, bookStats,
                            progress, false, 0, deviceStats, GlobalReadingStats::loadAggregated(deviceStats))
                      : makeUniqueNoThrow<BookStatsActivity>(renderer, mappedInput, title,
                                                             showBookStats ? cachePath : std::string{}, bookStats,
                                                             progress, false, 0, deviceStats);
  if (activity && showBookStats) activity->setSyncBookPath(path);
  return activity;
}

void HomeActivity::onFrontlightPanelOpened() {
  insetsBeforeFrontlightPanel = renderer.getViewableInsets();
  scaleBeforeFrontlightPanel = SETTINGS.uiScale;
  filenameFontBeforeFrontlightPanel = filenameFontSystem.fingerprint();
  statusSizeBeforeFrontlightPanel = SETTINGS.displayStatusBarTextSize;
  // Save the selection before changed theme metrics can reinterpret its index.
  initialBookPath = getCurrentBookPath();
}

void HomeActivity::onFrontlightPanelClosed() {
  if (scaleBeforeFrontlightPanel != SETTINGS.uiScale ||
      filenameFontBeforeFrontlightPanel != filenameFontSystem.fingerprint() ||
      statusSizeBeforeFrontlightPanel != SETTINGS.displayStatusBarTextSize ||
      insetsBeforeFrontlightPanel != renderer.getViewableInsets()) {
    // Drawer Settings keeps Home alive. Recreate its theme-specific controls,
    // cover snapshots and thumbnail loading state through the normal lifecycle.
    // ActivityManager owns the replacement; its heavy caches allocate onEnter,
    // after the outgoing Home has released its buffers in onExit.
    auto home = makeUniqueNoThrow<HomeActivity>(renderer, mappedInput, HomeMenuItem::NONE, HalDisplay::FAST_REFRESH,
                                                initialBookPath);
    if (home) {
      activityManager.replaceActivity(std::move(home));
      return;
    }
    LOG_ERR("HOME", "Cannot rebuild Home after layout change");
  }
  globalStats = GlobalReadingStats::load();
  showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
  allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
  // ActivityManager's pop path calls this hook under the RenderLock, which is
  // not recursive: locking it again here hangs the main loop for good (#107).
  updateHighlightedBookContext(true, RenderLockHeld::Yes);
  requestUpdate();
}

void HomeActivity::updateHighlightedBookContext(const bool allowChapterTitleRead, const RenderLockHeld lockHeld) {
  currentBookStats = BookReadingStats{};
  currentBookProgressPercent = -1.0f;
  currentBookChapterTitle.clear();

  const int idx = getHighlightedBookIndex();
  if (idx >= 0) {
    const RecentBook& book = recentBooks[idx];
    currentBookStats = loadRecentBookStats(book);
    currentBookProgressPercent = loadRecentBookProgress(book);
    if (allowChapterTitleRead && FsHelpers::hasEpubExtension(book.path)) {
      currentBookChapterTitle = loadEpubHighlightedChapterTitle(book);
    }
  }

  hasReadingStats =
      SETTINGS.shouldTrackReadingStats() && (hasAnyBookStats(currentBookStats) || hasAnyGlobalStats(globalStats) ||
                                             (showAllDevicesStats && hasAnyGlobalStats(allDevicesGlobalStats)));

  // After the first paint the render task reads what begin() rewrites.
  if (bookOrbitUi && firstRenderDone) {
    if (lockHeld == RenderLockHeld::Yes) {
      beginBookOrbitUi();
    } else {
      RenderLock lock;
      beginBookOrbitUi();
    }
  }
}

void HomeActivity::beginBookOrbitUi() {
  BookOrbitHomeUi::Source source;
  source.books = &recentBooks;
  source.stats = showAllDevicesStats ? &allDevicesGlobalStats : &globalStats;
  source.currentBookStats = &currentBookStats;
  source.currentBookProgress = currentBookProgressPercent;
  source.chapterTitle = &currentBookChapterTitle;
  source.recentBookCount = RECENT_BOOKS.getBooks().size();
  source.localFinishedBooks = globalStats.completedBooks;
  bookOrbitUi->begin(source);
}

// Home can open while the button that left the previous screen is still down.
bool HomeActivity::waitingForInitialFrontRelease() {
  if (!minimalSuppressInitialFrontRelease) return false;
  if (mappedInput.getReleasedFrontButton() >= 0) {
    minimalSuppressInitialFrontRelease = false;
    return true;
  }
  if (isAnyFrontButtonPressed(mappedInput)) return true;
  minimalSuppressInitialFrontRelease = false;
  return false;
}

void HomeActivity::openMinimalMenu() {
  const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
  minimalMenuOpen = true;
  minimalMenuIndex = std::max(0, findMenuActionIndex(menuItems, lastMinimalMenuAction));
  requestUpdate();
}

void HomeActivity::loopBookOrbitHome() {
  if (waitingForInitialFrontRelease()) return;
#if CROSSINK_APP_BACKGROUND_DOWNLOADS
  // A shelf's book reached the card: its checkmark.
  const uint32_t downloads = BookOrbitBackgroundDownloads::changeCount();
  if (downloads != backgroundDownloadChanges) {
    backgroundDownloadChanges = downloads;
    {
      RenderLock lock;
      bookOrbitUi->refreshOnCard();
    }
    requestUpdate();
  }
#endif

  const auto movePage = [this](const int delta) {
    bookOrbitUi->movePage(delta);
    requestUpdate();
  };
  const auto openMenu = [this] { openMinimalMenu(); };

  int tapped = -1;
  if (mappedInput.wasItemTapped(tapped)) {
    if (tapped == BookOrbitHomeUi::TAP_PREVIOUS_PAGE) {
      movePage(-1);
    } else if (tapped == BookOrbitHomeUi::TAP_NEXT_PAGE) {
      movePage(1);
    } else if (const auto* stop = bookOrbitUi->stopAt(tapped)) {
      activateBookOrbitStop(*stop);
    }
    return;
  }
  switch (mappedInput.wasSwipe()) {
    case MappedInputManager::SwipeDir::Left:
      movePage(1);
      return;
    case MappedInputManager::SwipeDir::Right:
      movePage(-1);
      return;
    case MappedInputManager::SwipeDir::Up:
      openMenu();
      return;
    case MappedInputManager::SwipeDir::Down:
      onSettingsOpen();
      return;
    case MappedInputManager::SwipeDir::None:
      break;
  }

  // A press seen here: the release that left the previous screen can arrive after Home opens.
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) backPressSeen = true;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && backPressSeen) {
    openMenu();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (const auto* stop = bookOrbitUi->selectedStop()) activateBookOrbitStop(*stop);
    return;
  }
  // Left and Right turn pages, as swipes do; Up and Down walk the tiles of the page.
  if (mappedInput.wasPressed(MappedInputManager::Button::Left)) {
    movePage(-1);
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    movePage(1);
    return;
  }
  const auto moveSelection = [this](const int delta) {
    bookOrbitUi->moveSelection(delta);
    requestUpdate();
  };
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Up}, [&] { moveSelection(-1); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Down}, [&] { moveSelection(1); });
}

bool HomeActivity::downloadInBackground(const BookOrbitHomeBook& book) {
#if CROSSINK_APP_BACKGROUND_DOWNLOADS
  if (!HomeWifi::isConnected()) return false;
  const auto queued = BookOrbitBackgroundDownloads::enqueue(book.id, book.title);
  if (queued == BookOrbitBackgroundDownloads::Enqueued::NoTask) return false;
  {
    RenderLock lock;
    GUI.drawPopup(renderer, queued == BookOrbitBackgroundDownloads::Enqueued::QueueFull
                                ? tr(STR_BOOKORBIT_DOWNLOAD_QUEUE_FULL)
                                : tr(STR_DOWNLOADING));
  }
  delay(1200);
  requestUpdate(true);
  return true;
#else
  (void)book;
  return false;
#endif
}

void HomeActivity::activateBookOrbitStop(const BookOrbitHomeUi::Stop& stop) {
  switch (stop.action) {
    case BookOrbitHomeUi::Action::OpenBook:
      if (stop.arg < recentBooks.size()) onSelectBook(recentBooks[stop.arg].path);
      break;
    case BookOrbitHomeUi::Action::OpenLibrary:
      onLibraryOpen();
      break;
    case BookOrbitHomeUi::Action::OpenSearch:
      activityManager.goToLibrary(/*openSearch=*/true);
      break;
    case BookOrbitHomeUi::Action::OpenStats:
      onReadingStatsOpen();
      break;
    case BookOrbitHomeUi::Action::OpenSavedItems:
      onSavedItemsOpen();
      break;
    case BookOrbitHomeUi::Action::OpenCatalogBook: {
      const BookOrbitHomeBook* book = bookOrbitUi->catalogBook(stop.arg);
      if (book == nullptr) break;
      std::string path;
      const bool onCard = BookOrbitDownloadIndex::lookup(book->id, path);
      if (onCard) {
        onSelectBook(path);
      } else if (downloadInBackground(*book)) {
        // On Home still: the shelf marks the book once it is on the card.
      } else {
        BookOrbitCatalogLink link;
        link.bookId = book->id;
        link.title = book->title;
        activityManager.goToBookOrbitCatalog(std::move(link));
      }
      break;
    }
    case BookOrbitHomeUi::Action::OpenCatalog:
      activityManager.goToBookOrbitCatalog();
      break;
    case BookOrbitHomeUi::Action::OpenAuthors:
    case BookOrbitHomeUi::Action::OpenSeries: {
      const bool authors = stop.action == BookOrbitHomeUi::Action::OpenAuthors;
      BookOrbitCatalogLink link;
      link.sectionId = authors ? "authors" : "series";
      link.title = authors ? tr(STR_HOME_AUTHORS) : tr(STR_HOME_SERIES);
      activityManager.goToBookOrbitCatalog(std::move(link));
      break;
    }
    case BookOrbitHomeUi::Action::OpenContinueReading: {
      BookOrbitCatalogLink link;
      link.sectionId = "continue-reading";
      link.title = tr(STR_CONTINUE_READING);
      activityManager.goToBookOrbitCatalog(std::move(link));
      break;
    }
    case BookOrbitHomeUi::Action::Refresh:
      silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_HOME_REFRESH);
      break;
    case BookOrbitHomeUi::Action::None:
      break;
  }
}

void HomeActivity::loadBookOrbitThumbnails() {
  // No "Loading" popup: Home is already on the panel, with a book icon where a thumb is
  // missing. Each render pass makes at most one thumb, then repaints to show it, so
  // input is answered between them. The reader usually made the current book's thumbs
  // already (EpubReaderActivity::tickHomeCoverPrep).
  recentsLoading = true;
  const int count = std::min(static_cast<int>(recentBooks.size()), BookOrbitHomeUi::MAX_BOOKS);
  for (int i = 0; i < count; i++) {
    RecentBook& book = recentBooks[static_cast<size_t>(i)];
    if (bookOrbitThumbTried & (1u << i)) continue;
    if (book.coverState == RecentBook::CoverState::Missing || !Storage.exists(book.path.c_str())) continue;
    const Rect slot = bookOrbitUi->coverSlot(i);
    const std::string path = BookOrbitHomeUi::coverPath(book, slot.width, slot.height);
    if (path.empty() || Storage.exists(path.c_str())) continue;
    bookOrbitThumbTried |= 1u << i;
    if (FsHelpers::hasEpubExtension(book.path)) {
      Epub epub(book.path, "/.crosspoint");
      if (!epub.load(true, true, Epub::XLocationLoadMode::Skip)) {
        LOG_ERR("HOME", "Cannot load EPUB cache for thumbnail: %s", book.path.c_str());
      } else if (!epub.hasDecodableCoverImage()) {
        // No cover, or one in a format nothing here decodes: stop asking for it.
        markCoverMissing(book);
      } else {
        epub.generateAdaptiveThumbBmp(slot.width, slot.height, &renderer, SETTINGS.getReaderFontId());
      }
    } else if (FsHelpers::hasXtcExtension(book.path)) {
      Xtc xtc(book.path, "/.crosspoint");
      if (xtc.load()) xtc.generateThumbBmp(static_cast<uint16_t>(slot.width), static_cast<uint16_t>(slot.height));
    }
    recentsLoading = false;
    bookOrbitUi->requestRepaint();
    requestUpdate();
    return;
  }
  // Covers a sync fetched but had no heap to decode. Wi-Fi is off here, and nothing but a
  // thumbnail generation competes for the heap.
  const bool pendingCovers = BookOrbitHomeStore::hasPendingCovers();
  if (pendingCovers) BookOrbitHomeStore::decodePendingCovers(nullptr, BookOrbitHomeLayout::coverSizes(renderer));
  recentsLoaded = true;
  recentsLoading = false;
  if (pendingCovers) {
    bookOrbitUi->requestRepaint();
    requestUpdate();
  }
}

void HomeActivity::onExit() {
  Activity::onExit();

  bookOrbitUi.reset();
  freeCoverBuffer();
}

bool HomeActivity::storeCoverBuffer() {
  // render() must have already set the cover rect; without it we'd be back to
  // cloning the whole framebuffer.
  if (coverRectW <= 0 || coverRectH <= 0) return false;
  freeCoverBuffer();
  const size_t needed = renderer.getRegionByteSize(coverRectX, coverRectY, coverRectW, coverRectH);
  if (needed == 0) return false;
  if (ESP.getFreeHeap() < needed || ESP.getMaxAllocHeap() < needed) {
    LOG_DBG("HOME", "Skipping cover buffer cache (%zu bytes, free=%u, maxAlloc=%u)", needed, ESP.getFreeHeap(),
            ESP.getMaxAllocHeap());
    return false;
  }
  coverBuffer = static_cast<uint8_t*>(malloc(needed));
  if (!coverBuffer) {
    LOG_ERR("HOME", "OOM: cover buffer (%u bytes)", (unsigned)needed);
    return false;
  }
  coverBufferSize = needed;
  if (!renderer.copyRegionToBuffer(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize)) {
    free(coverBuffer);
    coverBuffer = nullptr;
    coverBufferSize = 0;
    return false;
  }
  coverBufferInverted = SETTINGS.screenInverted != 0;
  return true;
}

bool HomeActivity::restoreCoverBuffer() {
  if (!coverBuffer || coverRectW <= 0 || coverRectH <= 0) return false;
  return renderer.copyBufferToRegion(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize);
}

void HomeActivity::freeCoverBuffer() {
  if (coverBuffer) {
    free(coverBuffer);
    coverBuffer = nullptr;
  }
  coverBufferSize = 0;
  coverBufferStored = false;
}

void HomeActivity::invalidateCoverCache() {
  coverRendered = false;
  freeCoverBuffer();
}

void HomeActivity::invalidatePolarityMismatchedCaches() {
  const bool darkModeEnabled = SETTINGS.screenInverted != 0;
  if (coverBufferStored && coverBufferInverted != darkModeEnabled) {
    invalidateCoverCache();
  }
}

void HomeActivity::loop() {
  if (quickActionsLongPowerHandled) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Power)) {
      quickActionsLongPowerHandled = false;
    }
    return;
  }

  if (SETTINGS.longPwrBtn == CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS &&
      mappedInput.isPressed(MappedInputManager::Button::Power) &&
      mappedInput.getHeldTime() >= SETTINGS.getPowerButtonLongPressDuration()) {
    quickActionsLongPowerHandled = true;
    handleShortcutAction(CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS);
    return;
  }

  if (quickActionsPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  if (bookOrbitUi && !minimalMenuOpen) {
    loopBookOrbitHome();
    return;
  }

  const int pressedFrontButton = mappedInput.getPressedFrontButton();
  const int releasedFrontButton = mappedInput.getReleasedFrontButton();

  if (waitingForInitialFrontRelease()) return;

  if (homeBookSwapLongPressHandled) {
    if (releasedFrontButton == HalGPIO::BTN_BACK || !mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK)) {
      homeBookSwapLongPressHandled = false;
    }
    return;
  }

  if (minimalMenuOpen) {
    const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
    const int menuCount = static_cast<int>(menuItems.size());
    if (menuCount <= 0) {
      minimalMenuOpen = false;
      minimalHomeNavIndex = -1;
      requestUpdate();
      return;
    }

    if (minimalMenuIndex >= menuCount) {
      minimalMenuIndex = menuCount - 1;
    }

    auto activateMinimalMenuAction = [this, &menuItems]() {
      lastMinimalMenuAction = menuItems[minimalMenuIndex].action;
      activityManager.setHomeMenuReturn(menuReturnForAction(lastMinimalMenuAction));
      LOG_INF("HOME", "Menu entry %d opened", minimalMenuIndex);
      switch (menuItems[minimalMenuIndex].action) {
        case HomeMenuAction::BrowseFiles:
          onFileBrowserOpen();
          break;
        case HomeMenuAction::Library:
          onLibraryOpen();
          break;
        case HomeMenuAction::Plugins:
          onPluginsOpen();
          break;
        case HomeMenuAction::BookOrbitCatalog:
          activityManager.goToBookOrbitCatalog();
          break;
        case HomeMenuAction::ReadingStats:
          onReadingStatsOpen();
          break;
        case HomeMenuAction::Bookmarks:
          onSavedItemsOpen();
          break;
        case HomeMenuAction::FileTransfer:
          onFileTransferOpen();
          break;
        case HomeMenuAction::Settings:
          onSettingsOpen();
          break;
        case HomeMenuAction::ContinueReading:
          break;
      }
    };

    int touchedMenuIndex = -1;
    if (mappedInput.wasItemTouchedDown(touchedMenuIndex) && touchedMenuIndex >= 0 && touchedMenuIndex < menuCount) {
      if (minimalMenuIndex != touchedMenuIndex) {
        minimalMenuIndex = touchedMenuIndex;
        requestUpdate();
      }
      return;
    }
    if (mappedInput.wasItemTapped(touchedMenuIndex) && touchedMenuIndex >= 0 && touchedMenuIndex < menuCount) {
      minimalMenuIndex = touchedMenuIndex;
      activateMinimalMenuAction();
      return;
    }

    int touchX = 0;
    int touchY = 0;
    if (mappedInput.wasScreenTouchDown(touchX, touchY) &&
        !containsPoint(MinimalTheme::buttonMenuPanelRect(renderer, menuCount), touchX, touchY)) {
      minimalMenuOpen = false;
      minimalHomeNavIndex = -1;
      requestUpdate();
      return;
    }

    buttonNavigator.onPreviousPress([this, menuCount] {
      minimalMenuIndex = ButtonNavigator::previousIndex(minimalMenuIndex, menuCount);
      requestUpdate();
    });
    buttonNavigator.onNextPress([this, menuCount] {
      minimalMenuIndex = ButtonNavigator::nextIndex(minimalMenuIndex, menuCount);
      requestUpdate();
    });
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      minimalMenuOpen = false;
      minimalHomeNavIndex = -1;
      LOG_INF("HOME", "Menu closed");
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      activateMinimalMenuAction();
    }
    return;
  }

  switch (mappedInput.wasSwipe()) {
    case MappedInputManager::SwipeDir::Down:
      minimalHomeNavIndex = 2;
      onSettingsOpen();
      return;
    case MappedInputManager::SwipeDir::Right:
      minimalHomeNavIndex = 1;
      onFileBrowserOpen();
      return;
    case MappedInputManager::SwipeDir::Up:
      minimalHomeNavIndex = 0;
      openMinimalMenu();
      return;
    case MappedInputManager::SwipeDir::Left:
      if (mappedInput.hasTouch() && canSwapHomeBook()) {
        showNextRecentBookOnHome();
        return;
      }
      break;
    case MappedInputManager::SwipeDir::None:
      break;
  }

  if (canSwapHomeBook() && mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK) &&
      mappedInput.getHeldTime() >= HOME_BOOK_SWAP_LONG_PRESS_MS) {
    homeBookSwapLongPressHandled = true;
    showNextRecentBookOnHome();
    return;
  }

  const int homeNavCount = minimalHomeNavCount(!recentBooks.empty());
  if (minimalHomeNavIndex >= homeNavCount) {
    minimalHomeNavIndex = homeNavCount - 1;
  }

  // Touch readers do not show the front-button hints, so retain their
  // existing side-button handling without moving the non-touch hint focus.
  if (mappedInput.hasTouch()) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Up)) {
      minimalHomeNavIndex = minimalHomeNavIndex < 0 ? homeNavCount - 1
                                                    : ButtonNavigator::previousIndex(minimalHomeNavIndex, homeNavCount);
      requestUpdate();
      return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Down)) {
      minimalHomeNavIndex = minimalHomeNavIndex < 0 ? 0 : ButtonNavigator::nextIndex(minimalHomeNavIndex, homeNavCount);
      requestUpdate();
      return;
    }
  }

  auto activateMinimalHomeNav = [this](int index) {
    switch (index) {
      case 0:
        openMinimalMenu();
        break;
      case 1:
        onFileBrowserOpen();
        break;
      case 2:
        onSettingsOpen();
        break;
      case 3:
        onContinueReading();
        break;
    }
  };

  int touchedHomeNav = -1;
  if (mappedInput.wasItemTouchedDown(touchedHomeNav) && touchedHomeNav >= 0 && touchedHomeNav < homeNavCount) {
    if (minimalHomeNavIndex != touchedHomeNav) {
      minimalHomeNavIndex = touchedHomeNav;
      requestUpdate();
    }
    return;
  }
  int touchedBookIndex = -1;
  if (mappedInput.wasCoverTouchedDown(touchedBookIndex) && touchedBookIndex >= 0 && !recentBooks.empty()) {
    if (minimalHomeNavIndex != 3) {
      minimalHomeNavIndex = 3;
      requestUpdate();
    }
    return;
  }
  if (mappedInput.wasItemTapped(touchedHomeNav) && touchedHomeNav >= 0 && touchedHomeNav < homeNavCount) {
    minimalHomeNavIndex = touchedHomeNav;
    activateMinimalHomeNav(minimalHomeNavIndex);
    return;
  }
  if (mappedInput.wasCoverTapped(touchedBookIndex) && touchedBookIndex >= 0 && !recentBooks.empty()) {
    minimalHomeNavIndex = 3;
    onContinueReading();
    return;
  }

  if (releasedFrontButton == HalGPIO::BTN_BACK) {
    minimalHomeNavIndex = 0;
    activateMinimalHomeNav(minimalHomeNavIndex);
    return;
  }
  if (releasedFrontButton == HalGPIO::BTN_CONFIRM) {
    minimalHomeNavIndex = 1;
    activateMinimalHomeNav(minimalHomeNavIndex);
    return;
  }
  if (releasedFrontButton == HalGPIO::BTN_LEFT) {
    minimalHomeNavIndex = 2;
    activateMinimalHomeNav(minimalHomeNavIndex);
    return;
  }
  if (releasedFrontButton == HalGPIO::BTN_RIGHT) {
    if (!recentBooks.empty()) {
      minimalHomeNavIndex = 3;
      activateMinimalHomeNav(minimalHomeNavIndex);
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    onContinueReading();
    return;
  }
}

bool HomeActivity::handleShortcutAction(const CrossPointSettings::SHORT_PWRBTN action) {
  if (action == CrossPointSettings::SHORT_PWRBTN::FILE_BROWSER) {
    onFileBrowserOpen();
    return true;
  }

  if (action != CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS) {
    return false;
  }

  if (quickActionsLongPowerHandled && mappedInput.wasReleased(MappedInputManager::Button::Power)) {
    quickActionsLongPowerHandled = false;
    return true;
  }

  QuickActions::showConfiguredPopup(
      quickActionsPopup, [this] { requestUpdate(); },
      [this](const auto selectedAction) {
        if (selectedAction == CrossPointSettings::SHORT_PWRBTN::FORCE_REFRESH) {
          // OptionPopup has already dismissed itself. Repaint Home before flushing
          // so the full refresh cannot preserve the popup in the panel image.
          initialRefreshMode = HalDisplay::FULL_REFRESH;
          requestUpdate();
          return;
        }
        dispatchShortcutAction(selectedAction);
      },
      [](const auto selectedAction) {
        return isPowerButtonActionAvailableOutsideReader(selectedAction) ||
               selectedAction == CrossPointSettings::SHORT_PWRBTN::FILE_BROWSER;
      });
  return true;
}

void HomeActivity::render(RenderLock&&) {
  if (quickActionsPopup.processRender(renderer, mappedInput)) {
    return;
  }

  invalidatePolarityMismatchedCaches();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int homeTop = metrics.homeTopPadding + UITheme::getHeaderRect(renderer, 0).y - metrics.topPadding;
  const auto displayHomeBuffer = [this] {
    renderer.displayBuffer(initialRefreshMode);
    initialRefreshMode = HalDisplay::FAST_REFRESH;
  };

  if (bookOrbitUi && !minimalMenuOpen) {
    bookOrbitUi->render(initialRefreshMode);
    initialRefreshMode = HalDisplay::FAST_REFRESH;
    firstRenderDone = true;
    if (!recentsLoaded && !recentsLoading) loadBookOrbitThumbnails();
    return;
  }

  renderer.clearScreen();

  if (minimalMenuOpen) {
    GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding), nullptr);
    const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
    GUI.drawButtonMenu(
        renderer, Rect{safe.x, homeTop, safe.width, std::max(0, safe.y + safe.height - homeTop)},
        static_cast<int>(menuItems.size()), minimalMenuIndex,
        [&menuItems](int index) { return menuItems[index].label; },
        [&menuItems](int index) { return menuItems[index].icon; });
    if (showMinimalHomeButtonHints(mappedInput)) {
      const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP),
                                                tr(STR_DIR_DOWN));
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    }
    displayHomeBuffer();
    return;
  }

  bool bufferRestored = coverBufferStored && restoreCoverBuffer();
  GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding), nullptr);

  coverRectX = safe.x;
  coverRectY = homeTop;
  coverRectW = safe.width;
  coverRectH = metrics.homeCoverTileHeight;

  GUI.drawRecentBookCover(renderer, Rect{safe.x, homeTop, safe.width, metrics.homeCoverTileHeight}, recentBooks,
                          selectorIndex, coverRendered, coverBufferStored, bufferRestored,
                          std::bind(&HomeActivity::storeCoverBuffer, this),
                          hasAnyBookStats(currentBookStats) ? &currentBookStats : nullptr, currentBookProgressPercent,
                          &globalStats, currentBookChapterTitle.c_str());

  const int homeNavCount = minimalHomeNavCount(!recentBooks.empty());
  if (minimalHomeNavIndex >= homeNavCount) {
    minimalHomeNavIndex = homeNavCount - 1;
  }
  if (showMinimalHomeButtonHints(mappedInput)) {
    MinimalTheme::setHomeButtonHintSelection(minimalHomeNavIndex);
    GUI.drawButtonHints(renderer, tr(STR_MENU), tr(STR_BROWSE), tr(STR_SETTINGS_SHORT),
                        recentBooks.empty() ? "" : tr(STR_READ));
  }

  displayHomeBuffer();

  if (!recentsLoaded && !recentsLoading) {
    recentsLoading = true;
    loadRecentCovers();
  }
}

void HomeActivity::onSelectBook(const std::string& path) { activityManager.goToReader(path); }

void HomeActivity::onFileBrowserOpen() { activityManager.goToFileBrowser(); }

void HomeActivity::onContinueReading() {
  if (recentBooks.empty()) return;

  onSelectBook(recentBooks.front().path);
}

void HomeActivity::onLibraryOpen() { activityManager.goToLibrary(); }

void HomeActivity::onSettingsOpen() { activityManager.goToSettings(); }

void HomeActivity::onFileTransferOpen() { activityManager.goToFileTransfer(); }

void HomeActivity::onPluginsOpen() { activityManager.goToPlugins(); }

void HomeActivity::onReadingStatsOpen() {
  if (!SETTINGS.shouldTrackReadingStats()) return;
  const int highlightedBookIdx = getHighlightedBookIndex();
  std::string bookTitle =
      highlightedBookIdx >= 0 ? recentBooks[highlightedBookIdx].title : std::string(tr(STR_READING_STATS));
  const bool hasBookStats =
      highlightedBookIdx >= 0 && (FsHelpers::hasEpubExtension(recentBooks[highlightedBookIdx].path) ||
                                  FsHelpers::hasXtcExtension(recentBooks[highlightedBookIdx].path));
  std::string cachePath = hasBookStats ? getRecentBookCachePath(recentBooks[highlightedBookIdx]) : std::string{};
  const bool showBookStats = !cachePath.empty() && BookStatsTracking::isBookEnabled(cachePath);
  if (!showBookStats) {
    cachePath.clear();
    bookTitle = tr(STR_READING_STATS);
  }
  const BookReadingStats displayBookStats = showBookStats ? currentBookStats : BookReadingStats{};
  const float progress = showBookStats ? currentBookProgressPercent : -1.0f;
  const std::string syncBookPath = showBookStats ? recentBooks[highlightedBookIdx].path : std::string{};
  if (showAllDevicesStats) {
    auto stats = std::make_unique<BookStatsActivity>(renderer, mappedInput, bookTitle, cachePath, displayBookStats,
                                                     progress, false, 0, globalStats, allDevicesGlobalStats, true);
    stats->setSyncBookPath(syncBookPath);
    startActivityForResult(std::move(stats), [this](const ActivityResult& result) {
      mappedInput.suppressNextConfirmRelease();
      const auto* statsResult = std::get_if<ReadingStatsResult>(&result.data);
      if (statsResult && statsResult->changed) {
        globalStats = GlobalReadingStats::load();
        showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
        allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
        updateHighlightedBookContext();
      }
      requestUpdate();
    });
  } else {
    auto stats = std::make_unique<BookStatsActivity>(renderer, mappedInput, bookTitle, cachePath, displayBookStats,
                                                     progress, false, 0, globalStats, true);
    stats->setSyncBookPath(syncBookPath);
    startActivityForResult(std::move(stats), [this](const ActivityResult& result) {
      mappedInput.suppressNextConfirmRelease();
      const auto* statsResult = std::get_if<ReadingStatsResult>(&result.data);
      if (statsResult && statsResult->changed) {
        globalStats = GlobalReadingStats::load();
        showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
        allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
        updateHighlightedBookContext();
      }
      requestUpdate();
    });
  }
}

void HomeActivity::onSavedItemsOpen() {
  auto savedItems = makeUniqueNoThrow<SavedItemsHomeActivity>(renderer, mappedInput);
  if (!savedItems) {
    LOG_ERR("HOME", "OOM: saved items activity (%u bytes)", static_cast<unsigned>(sizeof(SavedItemsHomeActivity)));
    requestUpdate();
    return;
  }
  startActivityForResult(std::move(savedItems), [this](const ActivityResult&) { requestUpdate(); });
}
