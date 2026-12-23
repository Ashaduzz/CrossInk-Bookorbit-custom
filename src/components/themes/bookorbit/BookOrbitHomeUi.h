#pragma once

#include <HalDisplay.h>

#include <array>
#include <cstdint>
#include <string>

#include "BookOrbitHomeLayout.h"
#include "BookOrbitHomeModel.h"
#include "BookOrbitHomePagesStore.h"
#include "BookOrbitHomeStops.h"
#include "components/HomeCoverCache.h"
#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;
struct BookOrbitHomePageContext;
struct BookOrbitHomeTile;

// The BookOrbit theme's Home: pages of tiles over the firmware's own status bar.
//
// Everything on screen comes from the SD card (BookOrbitHomeModel), so opening Home never
// waits on the network. The stop table (BookOrbitHomeStops) is computed once in begin()
// and stays immutable while the render task reads it, which lets loop() move the
// selection without taking the render lock. Moving the selection only touches the ring
// in the white gutter around a tile (see render()): no redraw, no SD read and no extra
// buffer. Each page is a layout of the grid with a widget per slot (BookOrbitHomePages),
// and each widget draws itself in its tile (widgets/BookOrbitHomeWidget.h).
class BookOrbitHomeUi final {
 public:
  using Action = BookOrbitHomeStops::Action;
  using Stop = BookOrbitHomeStops::Stop;
  using Source = BookOrbitHomeSource;

  static constexpr int MAX_BOOKS = BookOrbitHomeLayout::kMaxBooks;
  static constexpr int TAP_PREVIOUS_PAGE = 100;  // the previous layout while editing
  static constexpr int TAP_NEXT_PAGE = 101;      // the next layout while editing
  static constexpr int TAP_DONE = 102;           // ends the edit or the drawing

  BookOrbitHomeUi(GfxRenderer& renderer, const MappedInputManager& mappedInput);

  // Reads what the page on screen shows and lays the pages out. Call again when that data
  // changed; the next render() repaints the page.
  void begin(const Source& source);
  // What only the other pages show is read after Home is on screen: under the render lock,
  // and before the page changes.
  bool otherPagesPending() const { return (neededByAllPages() & ~loaded) != 0; }
  void loadOtherPages();

  // The portal's preview: that page of those pages, painted into the framebuffer only.
  // The caller holds the render lock and sends the framebuffer.
  void drawPreview(const Source& source, const BookOrbitHomePages::Config& shown, int page);

  // Paints the current page, or only moves the ring when that is all that changed.
  void render(HalDisplay::RefreshMode refreshMode);

  // Moves through the current page's tiles, wrapping at either end.
  // A download changed which shelf books are on the card.
  void refreshOnCard() {
    model.refreshOnCard();
    repaintRequested = true;
  }
  // New artwork is on the card: the next render() repaints the page.
  void requestRepaint() { repaintRequested = true; }
  void moveSelection(const int delta) { stops.moveSelection(delta); }
  void movePage(const int delta) { stops.movePage(delta); }
  // Null when the page has no stop to activate.
  const Stop* selectedStop() const { return stops.selectedStop(); }
  const Stop* stopAt(const int index) const { return stops.stopAt(index); }
  // The server book behind an OpenCatalogBook stop.
  const BookOrbitHomeBook* catalogBook(const int arg) const { return model.catalogBook(arg); }
  // The next book of the current one's series on the card; empty when there is none.
  const std::string& nextInSeriesPath() const { return model.book.nextPath; }
  // The current book's series and number, for the catalog to find what comes after it.
  const std::string& currentSeries() const { return model.book.series; }
  const std::string& currentSeriesIndex() const { return model.book.seriesIndex; }
  // My Words changed (a word deleted there): read the Words looked up widget's words again.
  void reloadSavedWords() {
    model.loadSavedWords();
    repaintRequested = true;
  }
  // The book behind a RateBook or OpenRatedBook stop; empty when there is none.
  const std::string& ratedBookPath(const Stop& stop) const {
    static const std::string kNone;
    const auto& r = model.ratings;
    if (stop.action == Action::RateBook && stop.arg < r.toRateCount) return r.toRate[stop.arg].path;
    if (stop.action == Action::OpenRatedBook && stop.arg < r.favouriteCount) return r.favourites[stop.arg].path;
    return kNone;
  }
  // The card book behind an OpenCardBook stop; null when it lists none there.
  const std::string* cardBookPath(const int arg) const {
    const BookOrbitHomeCardBooks::Book* book = model.cardBooks.bookForArg(arg);
    return book != nullptr && !book->path.empty() ? &book->path : nullptr;
  }

  // The shelves the shown pages list and the covers they draw, at which sizes. Rescaling
  // a dithered 1-bit image aliases badly, so thumbnails are generated at each of them.
  void coverPlan(BookOrbitHomeStore::CoverPlan& out) const;
  // False when a page shown lists a shelf the snapshot lacks, which the next sync fetches.
  bool shelvesSynced() const;

  // The menu's Customize, for the page on screen. Like begin(), the calls below rewrite
  // what the render task reads, so they run under the render lock. Those that save the
  // pages leave the caller to call begin() again.
  int pageOnScreen() const { return stops.pageAt(stops.currentPageIndex()); }
  void showPage(int page);
  bool pageCustomised() const;
  // Home is always first: it keeps its name and stays.
  bool isHomePage() const { return pageOnScreen() == 0; }
  bool canAddPage() const { return config.pageCount < BookOrbitHomePages::kMaxPages; }
  // Whether a page of that template shows with what Home has now.
  bool templateShown(BookOrbitHomePages::Template origin) const;
  void resetPage();
  // A page of that template after the one on screen; its number, or -1 when full.
  int addPage(BookOrbitHomePages::Template origin, const char* name);
  void renamePage(const char* name);
  void deletePage();
  // Where the page on screen moves one step left (-1) or right (1): past the next page
  // shown that way, those hidden keeping their order. -1 when it cannot: Home stays first.
  int pageMoveTarget(int delta) const;
  // Moves the page on screen that way; its number then, or -1.
  int movePageOnScreen(int delta);
  bool pagesAreDefault() const { return BookOrbitHomePages::isDefault(config); }
  // The default four pages again, every layout drawn deleted.
  void restoreDefaults();
  // The page's name, its own or its template's, as its title shows it after Home's.
  void pageName(int page, char* out, size_t size) const;
  // What a new page of that template is called until it is named.
  void newPageName(BookOrbitHomePages::Template origin, char* out, size_t size) const;

  // Edits the page on screen in place: its slots become the stops and the layouts take
  // turns. The widgets keep their reading order whatever the layout, so coming back to a
  // layout before finishing finds the page as it was.
  bool editing() const { return editedPage >= 0; }
  void startEditing();
  void changeLayout(int delta);
  BookOrbitHomePages::Widget slotWidget(int slot) const;
  void setSlotWidget(int slot, BookOrbitHomePages::Widget widget);
  // A Shelf slot's source; null for another widget.
  const BookOrbitHomeShelfSource* slotShelf(int slot) const;
  // Makes the slot a shelf of that source. False, leaving it as it was, when the pages
  // would list more different shelves than a sync fetches.
  bool setSlotShelf(int slot, const BookOrbitHomeShelfSource& source);
  // Saves the page when the edit changed it, and says so.
  bool finishEditing();

  // The layouts drawn on the device, by number. A layout a page shows stays.
  bool customLayoutExists(int index) const;
  bool canAddLayout() const;
  bool layoutInUse(int index) const { return BookOrbitHomePages::layoutInUse(config, index); }
  void deleteLayout(int index);
  void customLayoutName(int index, char* out, size_t size) const;
  // A name another layout has, a built-in one's included, takes a number: "Mosaic 2".
  void renameLayout(int index, const char* name);

  // Draws a custom layout over the page on screen: its cells become the stops. -1 starts
  // a new one from the layout the page shows. False when the five are taken.
  bool drawing() const { return drawnLayout >= 0; }
  bool startDrawing(int index);
  // Moves the selected cell, wrapping around the row or the column.
  void moveCell(int columns, int rows);
  // The tile over that cell; no columns for none.
  BookOrbitHomePages::Slot cellTile(int cell) const;
  // A tile of that size over the cell. False, leaving the layout as it was, past
  // kMaxSlots tiles.
  bool placeTile(int cell, int columns, int rows);
  void removeTile(int cell);
  // Saves the layout when it changed and holds a tile, and says so.
  bool finishDrawing();

  // Empty when the book has no cover file to draw.
  static std::string coverPath(const RecentBook& book, int width, int height);

 private:
  // What a widget reads from the card on top of what every page does (model.load()).
  enum Need : uint32_t {
    CARD = 1u << 0,
    DEVICE = 1u << 1,
    BOOK = 1u << 2,
    BOOK_SERIES = 1u << 3,
    WORDS = 1u << 4,
    RECENT = 1u << 5,
    RATINGS = 1u << 6,
    FAVOURITES = 1u << 7,
    TO_RATE = 1u << 8,
    DOWNLOADS = 1u << 9,
    CARD_BOOKS = 1u << 10,
  };
  void layOut(const Source& source, int firstPage);
  uint32_t neededBy(int page) const;
  uint32_t neededByAllPages() const;
  void loadFor(uint32_t needs);
  BookOrbitHomePageContext pageContext() const;
  bool pageShown(int page) const;
  BookOrbitHomeTile tileAt(int page, int slot) const;
  void addPageStops(const BookOrbitHomePageContext& context, int page);
  void addCellStops();
  void buildStops();
  int shelfFor(const BookOrbitHomeShelfSource& source, int slot) const;
  void savePages();
  void keepNameApart(int page);
  void keepNamesApart();
  void keepLayoutNameApart(int index);
  void drawEmptySlot(const BookOrbitHomeTile& tile) const;
  void drawDraft() const;
  void drawTitle(int page) const;
  void paintPage(int page);
  void drawTopBar() const;
  void drawNavigation(int page) const;
  void drawRing(int stopIndex, bool state) const;
  void registerTouchTargets() const;
  uint32_t framebufferHash() const;

  GfxRenderer& renderer;
  const MappedInputManager& mappedInput;
  // PSRAM copies of the covers painted so far; freed with Home, so before a book opens.
  mutable KeyedCoverCache coverCache{renderer};
  BookOrbitHomeModel model;
  BookOrbitHomeLayout::Grid layout;
  BookOrbitHomeStops stops;
  // The pages as saved, read in begin(), and what each page shows: the saved pages or
  // today's screens.
  BookOrbitHomePages::Config config;
  std::array<BookOrbitHomePages::Page, BookOrbitHomePages::kMaxPages> pages{};
  bool showRing = false;
  uint32_t loaded = 0;  // Need bits

  // The page being edited, -1 for none; its widgets and their shelves in reading order,
  // those past the layout's slots included; the page as it was.
  int editedPage = -1;
  std::array<BookOrbitHomePages::Widget, BookOrbitHomePages::kMaxSlots> editedWidgets{};
  std::array<uint8_t, BookOrbitHomePages::kMaxSlots> editedShelves{};
  BookOrbitHomePages::Page pageBeforeEdit;

  // The custom layout being drawn, -1 for none, and its tiles so far.
  int drawnLayout = -1;
  BookOrbitHomePages::CustomLayout draft;

  // What the framebuffer holds, owned by the render task.
  bool painted = false;
  bool repaintRequested = true;
  int paintedPage = -1;
  int paintedStop = -1;
  uint32_t paintedHash = 0;
  // The status bar's Wi-Fi icon as last painted: a change repaints just the top bar.
  bool paintedWifi = false;
  int pageTurnsSinceHalfRefresh = 0;
};
