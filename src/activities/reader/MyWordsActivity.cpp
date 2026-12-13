#include "MyWordsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "DictionaryDefinitionActivity.h"
#include "MappedInputManager.h"
#include "Memory.h"
#include "SdCardFontSystem.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/HeaderDate.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/Dictionary.h"
#include "util/DictionaryActivityUtils.h"
#include "util/DictionaryRegistry.h"

namespace fui = freeink::ui;

MyWordsActivity::MyWordsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("MyWords", renderer, mappedInput),
      controller(renderer, mappedInput, *this, noBookCachePath),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void MyWordsActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  topIndex = 0;
  visibleRows = 1;
  uiReady = false;
  showingDefinition = false;
  definitionFontId = 0;
  definitionFontTried = false;
  hasDictionary = Dictionary::exists();
  if (!hasDictionary) {
    // A dictionary copied to the card but not chosen yet: discovery selects the first one,
    // as the reader menu's does. The registry's list is not needed after that.
    dictionaryRegistry.discover();
    dictionaryRegistry.clear();
    hasDictionary = Dictionary::exists();
  }
  entries = makeUniqueNoThrow<SavedWords::Entry[]>(SavedWords::kMaxWords);
  uiItems = makeUniqueNoThrow<fui::ListItem[]>(SavedWords::kMaxWords);
  definition = makeUniqueNoThrow<char[]>(SavedWords::kDefinitionSize);
  if (!entries || !uiItems || !definition) {
    LOG_ERR("WORDS", "OOM: My Words (%u bytes)",
            static_cast<unsigned>(SavedWords::kMaxWords * (sizeof(SavedWords::Entry) + sizeof(fui::ListItem))));
    entries.reset();
    uiItems.reset();
    definition.reset();
  }
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &MyWordsActivity::onRowEvent, this);
  app.setScreen(&MyWordsActivity::listScreen, this);
  reloadEntries();
  requestUpdate();
}

void MyWordsActivity::onExit() {
  controller.onExit();
  releaseDefinitionFont();
  entries.reset();
  uiItems.reset();
  definition.reset();
  Activity::onExit();
}

void MyWordsActivity::reloadEntries() {
  count = entries ? SavedWords::load(entries.get(), SavedWords::kMaxWords) : 0;
  for (int i = 0; i < count; ++i) {
    fui::ListItem item;
    item.label = entries[i].word;
    item.subtitle = entries[i].book[0] != '\0' ? entries[i].book : nullptr;
    item.actionValue = static_cast<int16_t>(i);
    uiItems[i] = item;
  }
  LOG_INF("WORDS", "My Words: %d words", count);
  selectedIndex = std::max(0, std::min(selectedIndex, count - 1));
  topIndex = scrollListBy(topIndex, 0, visibleRows, count);
}

void MyWordsActivity::openWord(const int index) {
  if (index < 0 || index >= count) return;
  selectedIndex = index;
  if (!SavedWords::readDefinition(entries[index], definition.get(), SavedWords::kDefinitionSize)) {
    // The file changed under the list: read it again.
    LOG_ERR("WORDS", "Saved definition of %s not found", entries[index].word);
    reloadEntries();
    requestUpdate();
    return;
  }
  LOG_INF("WORDS", "My Words: showing %s", entries[index].word);
  loadDefinitionFont();
  showingDefinition = true;
  requestUpdate();
}

void MyWordsActivity::loadDefinitionFont() {
  if (definitionFontTried) return;
  definitionFontTried = true;
  if (SETTINGS.dictionarySdFontFamilyName[0] == '\0') return;
  // Saved definitions keep pronunciation symbols the UI font lacks. A .ttf Dictionary Font
  // draws any glyph on demand; a .cpfont needs per-page glyph preparation, so it is skipped.
  RenderLock lock(*this);
  const DictionaryFontActivation activation = sdFontSystem.activateDictionaryFont(
      renderer, SETTINGS.dictionarySdFontFamilyName, SETTINGS.dictionaryFontPointSize);
  if (activation.usingDictionaryFont && !renderer.isSdCardFont(activation.fontId)) {
    definitionFontId = activation.fontId;
    LOG_DBG("WORDS", "My Words: definition font %d", definitionFontId);
    return;
  }
  if (activation.usingDictionaryFont) sdFontSystem.restoreReaderFont(renderer);
}

void MyWordsActivity::releaseDefinitionFont() {
  if (definitionFontId != 0) sdFontSystem.restoreReaderFont(renderer);
  definitionFontId = 0;
  definitionFontTried = false;
}

void MyWordsActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<MyWordsActivity*>(user);
  if (event.value < 0 || event.value >= self->count) return;
  self->app.clearTapFlash();
  self->selectedIndex = event.value;
  if (event.longPress) {
    self->showDeleteConfirmation(false);
    return;
  }
  self->openWord(event.value);
}

void MyWordsActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<MyWordsActivity*>(user)->buildListScreen(screen);
}

void MyWordsActivity::buildListScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  setUiContentMargin(
      screen, renderer,
      fui::Insets{
          static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing), 0,
          static_cast<int16_t>(UITheme::getButtonHintsReserve(renderer) + metrics.verticalSpacing), 0});

  fui::ListProps props;
  props.items = uiItems.get();
  props.count = static_cast<uint16_t>(count);
  props.selectedIndex = static_cast<int16_t>(selectedIndex);
  props.topIndex = static_cast<uint16_t>(topIndex);
  props.action = ACTION_ROW;
  props.inputMask = static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress);
  // The word in bold, its book under it in the small text.
  props.labelText = screen.theme().bodyText;
  props.labelText.bold = true;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  const auto rows = configureUiList(props, screen.theme(), screen.body());
  visibleRows = rows > 0 ? rows : 1;
  topIndex = scrollListBy(topIndex, 0, visibleRows, count);
  props.topIndex = static_cast<uint16_t>(topIndex);
  screen.list(props);
}

void MyWordsActivity::showDeleteConfirmation(const bool ignoreInitialConfirmRelease) {
  if (selectedIndex < 0 || selectedIndex >= count) return;
  auto confirmation =
      makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, std::string(tr(STR_DELETE)) + "?",
                                              entries[selectedIndex].word, ignoreInitialConfirmRelease, true);
  if (!confirmation) {
    LOG_ERR("WORDS", "OOM: ConfirmationActivity");
    return;
  }
  startActivityForResult(std::move(confirmation), [this](const ActivityResult& result) {
    if (!result.isCancelled) {
      SavedWords::remove(entries[selectedIndex].word);
      reloadEntries();
    }
    requestUpdate();
  });
}

void MyWordsActivity::loop() {
  if (controller.isActive()) {
    switch (controller.handleInput()) {
      case DictionaryLookupController::LookupEvent::FoundDefinition: {
        // No book: nothing goes to a book's Lookup History or back into My Words.
        auto full = makeUniqueNoThrow<DictionaryDefinitionActivity>(
            renderer, mappedInput, controller.getFoundWord(), controller.getFoundLocation(), true, "", false, "",
            LookupHistory::Status::NotFound, nullptr, nullptr, SETTINGS.dictionarySdFontFamilyName,
            SETTINGS.dictionaryFontPointSize);
        if (!full) {
          LOG_ERR("WORDS", "OOM allocating DictionaryDefinitionActivity (%u bytes)",
                  static_cast<unsigned>(sizeof(DictionaryDefinitionActivity)));
          requestUpdate();
          break;
        }
        // The full lookup restores the reader font when it closes, which can unload ours.
        definitionFontId = 0;
        definitionFontTried = false;
        startActivityForResult(std::move(full), [this](const ActivityResult&) {
          if (showingDefinition) loadDefinitionFont();
          requestUpdate();
        });
        break;
      }
      case DictionaryLookupController::LookupEvent::NotFoundDismissedBack:
      case DictionaryLookupController::LookupEvent::NotFoundDismissedDone:
      case DictionaryLookupController::LookupEvent::Cancelled:
        requestUpdate();
        break;
      default:
        break;
    }
    return;
  }

  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    if (showingDefinition) {
      showingDefinition = false;
      requestUpdate();
    } else {
      DictUtils::cancelAndFinish(*this);
    }
    return;
  }

  if (showingDefinition) {
    loopDefinition();
  } else {
    loopList();
  }
}

void MyWordsActivity::loopDefinition() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    showingDefinition = false;
    requestUpdate();
    return;
  }
  if (hasDictionary && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    controller.startLookup(entries[selectedIndex].word, false);
    return;
  }
  // Up and Down step through the words without going back to the list.
  buttonNavigator.onNextRelease([this] {
    if (selectedIndex + 1 < count) openWord(selectedIndex + 1);
  });
  buttonNavigator.onPreviousRelease([this] {
    if (selectedIndex > 0) openWord(selectedIndex - 1);
  });
}

void MyWordsActivity::loopList() {
  if (count == 0) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) DictUtils::cancelAndFinish(*this);
    return;
  }

  // Long press Confirm: open the delete confirmation at the hold threshold.
  if (mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= Dictionary::LONG_PRESS_MS) {
    showDeleteConfirmation(true);
    return;
  }

  if (uiReady) {
    const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
    if (snap.touchPressed || snap.touchReleased) {
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;
    }
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    const int delta = swipe == MappedInputManager::SwipeDir::Up ? visibleRows : -visibleRows;
    const int next = scrollListBy(topIndex, delta, visibleRows, count);
    if (next != topIndex) {
      topIndex = next;
      requestUpdate();
    }
    return;
  }

  const int pageItems = visibleRows;
  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, count);
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, count);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, count);
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, count);
    requestUpdate();
  });
  buttonNavigator.onNextContinuous([this, pageItems] {
    selectedIndex = ButtonNavigator::nextPageIndex(selectedIndex, count, pageItems);
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, count);
    requestUpdate();
  });
  buttonNavigator.onPreviousContinuous([this, pageItems] {
    selectedIndex = ButtonNavigator::previousPageIndex(selectedIndex, count, pageItems);
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, count);
    requestUpdate();
  });

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    openWord(selectedIndex);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    DictUtils::cancelAndFinish(*this);
  }
}

void MyWordsActivity::renderDefinition() {
  const SavedWords::Entry& entry = entries[selectedIndex];
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, entry.word, true);
  } else {
    GUI.drawHeader(renderer, header, entry.word);
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int left = safe.x + metrics.contentSidePadding;
  const int width = safe.width - 2 * metrics.contentSidePadding;
  const int bottom = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - metrics.verticalSpacing;
  int y = header.y + header.height + metrics.verticalSpacing;

  // Where and when it was looked up.
  char source[SavedWords::kBookSize + 32];
  char date[24] = "";
  if (entry.savedAt != 0) formatLocalDateText(date, sizeof(date), entry.savedAt);
  snprintf(source, sizeof(source), "%s%s%s", entry.book, entry.book[0] != '\0' && date[0] != '\0' ? " \xc2\xb7 " : "",
           date);
  if (source[0] != '\0') {
    renderer.drawText(UI_10_FONT_ID, left, y, renderer.truncatedText(UI_10_FONT_ID, source, width).c_str(), true,
                      EpdFontFamily::ITALIC);
    y += renderer.getLineHeight(UI_10_FONT_ID) + metrics.verticalSpacing;
  }

  // The saved start of the definition, a paragraph a line break, cut with an ellipsis at the
  // bottom. The text is at most kDefinitionSize bytes, so it fits about a screen.
  const int fontId = definitionFontId != 0 ? definitionFontId : UI_12_FONT_ID;
  const int lineHeight = renderer.getLineHeight(fontId);
  char* paragraph = definition.get();
  while (paragraph && *paragraph != '\0' && y + lineHeight <= bottom) {
    char* end = strchr(paragraph, '\n');
    if (end) *end = '\0';
    const int room = std::max(1, (bottom - y) / lineHeight);
    for (const auto& line : renderer.wrappedText(fontId, paragraph, width, room)) {
      renderer.drawText(fontId, left, y, line.c_str());
      y += lineHeight;
    }
    if (end) *end = '\n';
    paragraph = end ? end + 1 : nullptr;
  }

  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), hasDictionary ? tr(STR_LOOKUP_SHORT) : "",
                            tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void MyWordsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (controller.render()) return;

  if (showingDefinition) {
    renderDefinition();
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_MY_WORDS), true);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_MY_WORDS));
  }

  if (count == 0) {
    const int contentTop =
        TouchHeaderBackButton::contentTop(renderer, mappedInput) + UITheme::getInstance().getMetrics().verticalSpacing;
    const int midY =
        contentTop + (renderer.getScreenHeight() - contentTop - UITheme::getButtonHintsReserve(renderer)) / 2;
    const int width = renderer.getScreenWidth() - 2 * UITheme::getInstance().getMetrics().contentSidePadding;
    int y = midY - renderer.getLineHeight(UI_10_FONT_ID);
    for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, tr(STR_MY_WORDS_EMPTY), width, 3)) {
      renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str());
      y += renderer.getLineHeight(UI_10_FONT_ID);
    }
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;

  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
