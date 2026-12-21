#pragma once

#include <Epub.h>
#include <Epub/search/BookTextSearch.h>
#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <atomic>
#include <memory>

#include "../Activity.h"
#include "util/ButtonNavigator.h"

// This fork's Search Book: the reader keeps the last search for the rest of the session,
// so the list reopens on the match last opened and Next/Previous Match can step through it.
struct BookSearchState {
  char query[booksearch::QUERY_MAX_BYTES + 1] = {};
  char needle[booksearch::NEEDLE_MAX_BYTES + 1] = {};
  size_t needleLen = 0;
  // MAX_MATCHES entries (~8 KB), taken with the first search and kept with the state.
  std::unique_ptr<booksearch::Match[]> matches;
  uint16_t count = 0;
  bool limited = false;  // the list stopped at MAX_MATCHES
  int16_t current = -1;  // the match last opened
};

// Types the query, reads every chapter for it, then lists the matches.
// Result: SearchMatchResult with the chosen match's index in the state.
class BookSearchActivity final : public Activity {
 public:
  BookSearchActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::shared_ptr<Epub> epub,
                     BookSearchState& state);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool isReaderActivity() const override { return true; }
  bool allowPowerAsConfirmInReaderMode() const override { return true; }
  bool preventAutoSleep() override { return phase == Phase::Searching; }

 private:
  enum class Phase : uint8_t { Typing, Searching, Results };

  std::shared_ptr<Epub> epub;
  BookSearchState& state;
  Phase phase = Phase::Typing;
  booksearch::ChapterTextScanner scanner;
  int nextSpine = 0;
  int spineCount = 0;
  uint32_t lastProgressDrawMs = 0;
  uint8_t readBuffer[1024] = {};  // the section HTML cache is read through this

  // Row 0 is New Search; row i + 1 is match i.
  int selectedIndex = 0;
  int topIndex = 0;
  int visibleRows = 1;
  char rowChapter[96] = {};  // SDK rowProvider consumes this before asking for the next row
  ButtonNavigator buttonNavigator;
  using UiApp = freeink::ui::FreeInkApp<20, 4>;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  std::atomic<bool> uiReady{false};

  void openKeyboard();
  void startSearch(const std::string& text);
  void scanNextChapter();
  void finishSearch();
  void showResults();
  void chooseRow(int row);
  void cancel();

  static void provideRow(void* user, uint16_t index, freeink::ui::ListItem& item);
  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);
};
