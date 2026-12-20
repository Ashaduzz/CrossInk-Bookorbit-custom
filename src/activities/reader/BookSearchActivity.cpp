#include "BookSearchActivity.h"

#include <Epub/Section.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "FilenameFontSystem.h"
#include "MappedInputManager.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"

namespace fui = freeink::ui;
namespace {
constexpr fui::ActionId ACTION_ROW = 1;
// E-ink refreshes are slow: redraw the progress line at most this often.
constexpr uint32_t PROGRESS_REDRAW_MS = 800;
// Inflate is the slowest part of a search; small chunks keep its buffer small.
constexpr size_t INFLATE_CHUNK_BYTES = 1024;
}  // namespace

BookSearchActivity::BookSearchActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                       std::shared_ptr<Epub> epub, BookSearchState& state)
    : Activity("BookSearch", renderer, mappedInput),
      epub(std::move(epub)),
      state(state),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void BookSearchActivity::onEnter() {
  Activity::onEnter();
  {
    RenderLock lock(*this);
    filenameFontSystem.ensureLoaded(renderer);
  }
  uiReady = false;
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &BookSearchActivity::onRowEvent, this);
  app.setScreen(&BookSearchActivity::listScreen, this);
  if (state.needleLen > 0 && state.matches) {
    // The last search: back on the match last opened (row 0 is New Search).
    showResults();
    selectedIndex = state.count == 0 ? 0 : (state.current >= 0 ? state.current + 1 : 1);
  } else {
    openKeyboard();
  }
}

void BookSearchActivity::onExit() {
  // A search left half way still frees its parser.
  scanner.endChapter();
  Activity::onExit();
}

void BookSearchActivity::openKeyboard() {
#ifdef SIMULATOR
  // Integration scenarios cannot type on the keyboard: this text answers it.
  if (const char* simQuery = std::getenv("CROSSINK_SIM_BOOK_SEARCH_QUERY")) {
    startSearch(simQuery);
    return;
  }
#endif
  phase = Phase::Typing;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SEARCH_BOOK),
                                                           std::string(state.query), booksearch::QUERY_MAX_BYTES);
  if (!keyboard) {
    LOG_ERR("SRCH", "OOM: search keyboard");
    cancel();
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    RenderLock lock(*this);
    if (result.isCancelled) {
      // Back from the keyboard: to the last results, or out when there are none.
      if (state.needleLen > 0 && state.matches) {
        showResults();
      } else {
        cancel();
      }
      return;
    }
    startSearch(std::get<KeyboardResult>(result.data).text);
  });
}

void BookSearchActivity::startSearch(const std::string& text) {
  char needle[sizeof(state.needle)];
  const size_t needleLen = booksearch::foldText(text.c_str(), needle, sizeof(needle));
  if (needleLen == 0) {
    LOG_INF("SRCH", "Nothing to search for");
    if (state.needleLen > 0 && state.matches) {
      showResults();
    } else {
      cancel();
    }
    return;
  }
  if (!state.matches) {
    state.matches = makeUniqueNoThrow<booksearch::Match[]>(booksearch::MAX_MATCHES);
    if (!state.matches) {
      LOG_ERR("SRCH", "OOM: %u search matches", static_cast<unsigned>(booksearch::MAX_MATCHES));
      cancel();
      return;
    }
  }
  snprintf(state.query, sizeof(state.query), "%s", text.c_str());
  std::memcpy(state.needle, needle, needleLen + 1);
  state.needleLen = needleLen;
  state.count = 0;
  state.limited = false;
  state.current = -1;
  scanner.setTarget(state.needle, state.needleLen, state.matches.get(), booksearch::MAX_MATCHES);
  nextSpine = 0;
  spineCount = epub ? epub->getSpineItemsCount() : 0;
  lastProgressDrawMs = 0;
  phase = Phase::Searching;
  LOG_INF("SRCH", "Searching %d chapters for '%s'", spineCount, state.query);
  requestUpdate();
}

void BookSearchActivity::scanNextChapter() {
  const int spine = nextSpine++;
  if (!scanner.beginChapter(static_cast<uint16_t>(spine))) return;
  // A chapter opened before keeps its unzipped XHTML in the section cache: read that, it is
  // the same bytes without the inflate. Otherwise stream it from the EPUB.
  const std::string cached = Section::htmlCachePath(*epub, spine);
  bool streamed = false;
  if (Storage.exists(cached.c_str())) {
    FsFile file;
    if (Storage.openFileForRead("SRCH", cached, file)) {
      streamed = true;
      while (true) {
        const int read = file.read(readBuffer, sizeof(readBuffer));
        if (read <= 0) break;
        if (scanner.write(readBuffer, static_cast<size_t>(read)) != static_cast<size_t>(read)) break;
      }
      file.close();
    }
  }
  if (!streamed) {
    const auto href = epub->getSpineItem(spine).href;
    if (!epub->readItemContentsToStream(href, scanner, INFLATE_CHUNK_BYTES, /*allowEarlyStop=*/true)) {
      LOG_ERR("SRCH", "Could not read spine %d (%s), maxAlloc=%u", spine, href.c_str(),
              static_cast<unsigned>(ESP.getMaxAllocHeap()));
    }
  }
  scanner.endChapter();
}

void BookSearchActivity::finishSearch() {
  RenderLock lock(*this);
  state.count = scanner.count();
  state.limited = scanner.full();
  LOG_INF("SRCH", "'%s': %u matches%s", state.query, static_cast<unsigned>(state.count),
          state.limited ? " (limit)" : "");
  showResults();
  selectedIndex = state.count > 0 ? 1 : 0;
}

void BookSearchActivity::showResults() {
  phase = Phase::Results;
  topIndex = 0;
  selectedIndex = 0;
  requestUpdate();
}

void BookSearchActivity::chooseRow(const int row) {
  if (row == 0) {
    openKeyboard();
    return;
  }
  const int index = row - 1;
  if (index < 0 || index >= state.count) return;
  state.current = static_cast<int16_t>(index);
  setResult(SearchMatchResult{static_cast<uint16_t>(index)});
  finish();
}

void BookSearchActivity::cancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void BookSearchActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<BookSearchActivity*>(user);
  if (self->phase != Phase::Results || event.value < 0 || event.value > self->state.count) return;
  self->selectedIndex = event.value;
  self->app.clearTapFlash();
  self->chooseRow(event.value);
}

void BookSearchActivity::loop() {
  if (phase == Phase::Typing) return;
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  const bool back = TouchHeaderBackButton::wasTapped(mappedInput, header) ||
                    mappedInput.wasReleased(MappedInputManager::Button::Back);

  if (phase == Phase::Searching) {
    if (back) {
      // Stop here and keep what was found so far.
      LOG_INF("SRCH", "Search stopped at chapter %d of %d", nextSpine, spineCount);
      finishSearch();
      return;
    }
    if (nextSpine < spineCount && !scanner.full()) {
      scanNextChapter();
      const uint32_t now = millis();
      if (now - lastProgressDrawMs >= PROGRESS_REDRAW_MS) {
        lastProgressDrawMs = now;
        requestUpdate();
      }
      return;
    }
    finishSearch();
    return;
  }

  RenderLock lock(*this);
  if (back) {
    cancel();
    return;
  }
  const int total = state.count + 1;
  if (uiReady) {
    const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
    if (snap.touchPressed || snap.touchReleased) {
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;
    }
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    chooseRow(selectedIndex);
    return;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    const int next = scrollListBy(topIndex, swipe == MappedInputManager::SwipeDir::Up ? visibleRows : -visibleRows,
                                  visibleRows, total);
    if (next != topIndex) {
      topIndex = next;
      requestUpdate();
    }
    return;
  }
  const auto move = [this, total](const int next) {
    selectedIndex = next;
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, total);
    requestUpdate();
  };
  buttonNavigator.onNextRelease([this, total, &move] { move(ButtonNavigator::nextIndex(selectedIndex, total)); });
  buttonNavigator.onPreviousRelease(
      [this, total, &move] { move(ButtonNavigator::previousIndex(selectedIndex, total)); });
  buttonNavigator.onNextContinuous(
      [this, total, &move] { move(ButtonNavigator::nextPageIndex(selectedIndex, total, visibleRows)); });
  buttonNavigator.onPreviousContinuous(
      [this, total, &move] { move(ButtonNavigator::previousPageIndex(selectedIndex, total, visibleRows)); });
}

void BookSearchActivity::provideRow(void* user, const uint16_t index, fui::ListItem& item) {
  auto* self = static_cast<BookSearchActivity*>(user);
  item.actionValue = static_cast<int16_t>(index);
  if (index == 0) {
    // The count sits under "New Search": not every theme draws a header subtitle.
    char* count = self->rowChapter;
    const size_t size = sizeof(self->rowChapter);
    if (self->state.count == 0) {
      snprintf(count, size, "%s", tr(STR_SEARCH_NO_MATCHES));
    } else if (self->state.count == 1) {
      snprintf(count, size, "%s", tr(STR_SEARCH_ONE_MATCH));
    } else {
      snprintf(count, size, self->state.limited ? tr(STR_SEARCH_FIRST_MATCHES_FORMAT) : tr(STR_SEARCH_MATCHES_FORMAT),
               static_cast<unsigned>(self->state.count));
    }
    item.label = tr(STR_NEW_SEARCH);
    item.subtitle = count;
    return;
  }
  if (index > self->state.count) return;
  const booksearch::Match& match = self->state.matches[index - 1];
  item.label = match.snippet;
  const int tocIndex = self->epub->getTocIndexForSpineIndex(match.spineIndex);
  if (tocIndex >= 0) {
    snprintf(self->rowChapter, sizeof(self->rowChapter), "%s", self->epub->getTocItem(tocIndex).title.c_str());
  } else {
    snprintf(self->rowChapter, sizeof(self->rowChapter), "%s", tr(STR_UNKNOWN_CHAPTER));
  }
  item.subtitle = self->rowChapter;
}

void BookSearchActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<BookSearchActivity*>(user)->buildListScreen(screen);
}

void BookSearchActivity::buildListScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  setUiContentMargin(screen, renderer,
                     fui::Insets{static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput, safe.y)),
                                 static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
                                 static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height),
                                 static_cast<int16_t>(safe.x)});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  if (phase == Phase::Searching) {
    char progress[64];
    snprintf(progress, sizeof(progress), tr(STR_SEARCHING_CHAPTER_FORMAT),
             static_cast<unsigned>(std::min(nextSpine + 1, spineCount)), static_cast<unsigned>(spineCount));
    screen.centeredText(progress, screen.theme().bodyText);
    return;
  }
  if (phase != Phase::Results) return;
  FilenameUiFontScope fonts(uiTarget, renderer);
  fui::ListProps props;
  props.rowProvider = &BookSearchActivity::provideRow;
  props.rowProviderCtx = this;
  props.count = static_cast<uint16_t>(state.count + 1);
  props.selectedIndex = static_cast<int16_t>(selectedIndex);
  props.action = ACTION_ROW;
  props.inputMask = static_cast<uint16_t>(fui::InputTouch);
  const fui::Rect bounds = screen.body();
  const auto rows = configureUiList(props, screen.theme(), bounds, UiListRowType::WithSubtitle);
  visibleRows = rows > 0 ? rows : 1;
  topIndex = followListSelection(selectedIndex, topIndex, visibleRows, state.count + 1);
  props.topIndex = static_cast<uint16_t>(topIndex);
  screen.list(props);
}

void BookSearchActivity::render(RenderLock&&) {
  if (phase == Phase::Typing) return;
  renderer.clearScreen();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, state.query, true);
  } else {
    GUI.drawHeader(renderer, header, state.query, nullptr, true);
  }
  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  const bool results = phase == Phase::Results;
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(results ? tr(STR_BACK) : tr(STR_CANCEL)),
                                            results ? tr(STR_SELECT) : "", results ? tr(STR_DIR_UP) : "",
                                            results ? tr(STR_DIR_DOWN) : "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
