#include "DictionaryLookupController.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdio>

#include "../activities/Activity.h"
#include "../activities/reader/DictionarySuggestionsActivity.h"
#include "CrossPointSettings.h"
#include "DictionaryLookupWorker.h"
#include "DictionaryRegistry.h"
#include "MappedInputManager.h"
#include "Memory.h"
#include "MemoryBudget.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/Dictionary.h"

DictionaryLookupController::DictionaryLookupController(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                       Activity& owner, const std::string& cachePath,
                                                       const bool allowCreateClipping)
    : renderer(renderer),
      mappedInput(mappedInput),
      owner(owner),
      cachePath(cachePath),
      allowCreateClipping_(allowCreateClipping) {}

DictionaryLookupController::~DictionaryLookupController() { onExit(); }

namespace {
constexpr int kDictionarySwitchTouchHeight = 56;
constexpr size_t kDictionaryNotFoundTitleCapacity = 96;

void dictionaryNotFoundTitle(char (&title)[kDictionaryNotFoundTitleCapacity]) {
  snprintf(title, sizeof(title), "%s: %s", tr(STR_DICTIONARY), tr(STR_NOT_FOUND));
}

void logDictionaryLookupTaskEnd() {
  MemoryBudget::logHeapShape("dict.lookup_done");
#if defined(ENABLE_SERIAL_LOG) && LOG_LEVEL >= 2
  LOG_DBG("HEAP", "stage=dict.lookup_stack highWater=%u", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
#endif
}

}  // namespace

void DictionaryLookupController::startLookup(const std::string& word, bool recordHistory, bool allowFallback) {
  allowFallback_ = allowFallback;
  searchingAltForms_ = false;
  hasAltForms_ = false;
  MemoryBudget::logHeapShape("dict.lookup_start");
  lookupWord = word;
  foundWord.clear();
  foundLocation = DictLocation{};
  lookupProgress = 0;
  lookupDone = false;
  lookupCancelled = false;
  lookupCancelRequested = false;
  lookupReadError = false;
  lookupMatchedStem = false;
  recordHistory_ = recordHistory;
  state = LookupState::LookingUp;
  // CLEANUP: on Auto-only commit, delete only this line (gate below stays — it's the Auto check)
  if (lookupToastEnabled_ && shouldShowPopup()) {
    // Toast overlay: draw popup directly over whatever the user is currently viewing.
    // RenderLock serializes against the render task — without it, a prior requestUpdate()
    // (e.g. from navigation) may still be mid-refresh, and concurrent framebuffer / SPI
    // access from two tasks crashes the e-ink driver.
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_DICT_LOOKING_UP));  // refreshes the panel itself
  } else if (!lookupToastEnabled_) {
    owner.requestUpdate();
  }
  if (!DictionaryLookupWorker::instance().start(*this)) {
    showMemoryErrorAndReset();
  }
}

void DictionaryLookupController::startLookupAsSuggestion(const std::string& word) {
  nextIsSuggestion = true;
  startLookup(word);
}

void DictionaryLookupController::setNotFound() {
  state = LookupState::NotFound;
  owner.requestUpdate();
}

void DictionaryLookupController::onExit() {
  lookupCancelRequested = true;
  DictionaryLookupWorker::instance().waitForOwner(*this);
}

void DictionaryLookupController::requestBack() {
  if (state == LookupState::LookingUp) {
    lookupCancelRequested = true;
  } else if (state != LookupState::Idle) {
    state = LookupState::Idle;
    nextIsSuggestion = false;
  }
  owner.requestUpdate();
}

DictionaryLookupController::LookupEvent DictionaryLookupController::handleInput() {
  if (state == LookupState::LookingUp) {
    if (lookupDone) {
      state = LookupState::Idle;
      if (lookupCancelRequested || lookupCancelled) {
        nextIsSuggestion = false;
        return LookupEvent::Cancelled;
      }

      if (foundLocation.found) {
        foundWord = std::move(foundLocation.headword);
        if (nextIsSuggestion)
          foundStatus = FoundStatus::Suggestion;
        else if (searchingAltForms_)
          foundStatus = FoundStatus::AltForm;
        else
          foundStatus = lookupMatchedStem ? FoundStatus::Stem : FoundStatus::Direct;
        nextIsSuggestion = false;
        return LookupEvent::FoundDefinition;
      }

      // Try alt forms
      if (!searchingAltForms_ && hasAltForms_) {
        state = LookupState::AltFormPrompt;
        owner.requestUpdate();
        return LookupEvent::None;
      }

      if (lookupReadError) {
        showReadError();
        return LookupEvent::None;
      }

      handleLookupFailed();
      return LookupEvent::None;
    }

    // Task still running — check for cancel
    if (!lookupCancelRequested && mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      lookupCancelRequested = true;
      owner.requestUpdate();
    }
    return LookupEvent::None;
  }

  if (state == LookupState::AltFormPrompt) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      searchingAltForms_ = true;
      lookupDone = false;
      state = LookupState::LookingUp;
      if (!DictionaryLookupWorker::instance().start(*this))
        showMemoryErrorAndReset();
      else
        owner.requestUpdate();
      return LookupEvent::None;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      state = LookupState::Idle;
      nextIsSuggestion = false;
      // Declining the optional alternate-form lookup completes this lookup.
      // The word-selection activity treats this the same as dismissing a
      // not-found result, so it returns to the reader instead of restoring
      // the selected word underneath the prompt.
      return LookupEvent::NotFoundDismissedBack;
    }
    return LookupEvent::None;
  }

  if (state == LookupState::NotFound || state == LookupState::ReadError) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      state = LookupState::Idle;
      return LookupEvent::SwitchDictionary;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      state = LookupState::Idle;
      return LookupEvent::NotFoundDismissedDone;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      state = LookupState::Idle;
      return LookupEvent::NotFoundDismissedBack;
    }
    return LookupEvent::None;
  }

  return LookupEvent::None;
}

bool DictionaryLookupController::render() {
  const auto& metrics = UITheme::getInstance().getMetrics();

  if (state == LookupState::LookingUp) {
    // Popup is drawn inline as a toast in startLookup(); nothing to do from the render task.
    // Returning false lets the activity's normal render run (e.g. on cancel, the page repaints
    // which naturally wipes the toast overlay).
    return false;
  }

  if (state == LookupState::AltFormPrompt) {
    renderer.clearScreen();
    const int pageWidth = renderer.getScreenWidth();
    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    {
      GUI.drawHeader(renderer, header, tr(STR_DICT_SEARCH_ALT_FORMS));
    }
    const int promptTop = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing;
    {
      // Keep the original alternate-form baseline on button-only devices while
      // giving multi-word phrases the same wrapped full-screen treatment.
      const int y = promptTop + renderer.getLineHeight(UI_10_FONT_ID);
      const int bottom =
          renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - metrics.verticalSpacing;
      const Rect textArea{metrics.contentSidePadding, y, std::max(1, pageWidth - metrics.contentSidePadding * 2),
                          std::max(1, bottom - y)};
      const int maxLines = std::max(1, textArea.height / renderer.getLineHeight(UI_10_FONT_ID));
      UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, y, lookupWord.c_str(), maxLines);
    }
    {
      const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_CONFIRM), "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    }
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return true;
  }

  if (state == LookupState::NotFound) {
    renderer.clearScreen();
    const int pageWidth = renderer.getScreenWidth();
    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    char title[kDictionaryNotFoundTitleCapacity];
    dictionaryNotFoundTitle(title);
    GUI.drawHeader(renderer, header, title);
    const int y = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing +
                  renderer.getLineHeight(UI_10_FONT_ID);
    const int bottom = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - metrics.verticalSpacing;
    const Rect textArea{metrics.contentSidePadding, y, std::max(1, pageWidth - metrics.contentSidePadding * 2),
                        std::max(1, bottom - y)};
    const int maxLines = std::max(1, textArea.height / renderer.getLineHeight(UI_10_FONT_ID));
    UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, y, lookupWord.c_str(), maxLines);
    const auto labels =
        mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_DONE), tr(STR_DICT_SWITCH), "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return true;
  }

  if (state == LookupState::ReadError) {
    GUI.drawPopup(renderer, tr(STR_DICT_READ_FAILED));
    const auto labels =
        mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_DONE), tr(STR_DICT_SWITCH), "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return true;
  }

  return false;
}

const char* DictionaryLookupController::getFailureMessage() const {
  if (state == LookupState::ReadError) return tr(STR_DICT_READ_FAILED);
  if (state == LookupState::NotFound) return tr(STR_NOT_FOUND);
  return "";
}

bool DictionaryLookupController::handleMultiSelect(WordSelectNavigator& navigator) {
  std::string msPhrase;
  const auto msAction = navigator.handleMultiSelectInput(mappedInput, msPhrase);
  if (msAction == WordSelectNavigator::MultiSelectAction::None) return false;
  switch (msAction) {
    case WordSelectNavigator::MultiSelectAction::PhraseReady:
      lookupOrPopup(msPhrase, navigator.getLookupSelectionWordCount());
      return true;
    case WordSelectNavigator::MultiSelectAction::ExitedMultiSelect:
    case WordSelectNavigator::MultiSelectAction::EnteredMultiSelect:
      owner.requestUpdate();
      return true;
    default:
      return true;
  }
}

bool DictionaryLookupController::handleConfirmLookup(const WordSelectNavigator& navigator) {
  if (!mappedInput.wasReleased(MappedInputManager::Button::Confirm)) return false;
  const auto* sel = navigator.getSelected();
  if (!sel) return true;  // consumed input even if nothing selected
  lookupOrPopup(navigator.getLookup(*sel), navigator.getLookupSelectionWordCount());
  return true;
}

void DictionaryLookupController::lookupOrPopup(const std::string& rawWord, const size_t highlightedWordCount) {
  shouldOfferAltForms_ = highlightedWordCount <= 3;
  std::string cleaned = Dictionary::cleanWord(rawWord);
  if (cleaned.empty()) {
    showNoWordPopup();
  } else {
    startLookup(cleaned);
  }
}

void DictionaryLookupController::showMemoryErrorAndReset() {
  {
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_MEMORY_ERROR));
  }
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  state = LookupState::Idle;
  owner.requestUpdate();
}

void DictionaryLookupController::showNoWordPopup() {
  {
    // Serialize with render task — see comment in startLookup() for the race this prevents.
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_DICT_NO_WORD));
  }
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  owner.requestUpdate();
}

void DictionaryLookupController::handleLookupFailed() {
  auto similar = Dictionary::findSimilar(lookupWord, 6, cachePath.c_str());
  if (!similar.empty()) {
    auto sugActivity = makeUniqueNoThrow<DictionarySuggestionsActivity>(renderer, mappedInput, std::move(similar));
    if (!sugActivity) {
      LOG_ERR("DICT", "OOM: DictionarySuggestionsActivity");
      nextIsSuggestion = false;
      showMemoryErrorAndReset();
      return;
    }
    fullScreenChildWasShown_ = true;
    owner.startActivityForResult(std::move(sugActivity), [this](const ActivityResult& result) {
      if (result.isCancelled) {
        setNotFound();
        return;
      }
      const auto& wr = std::get<WordResult>(result.data);
      startLookupAsSuggestion(wr.word);
    });
    return;
  }
  nextIsSuggestion = false;
  setNotFound();
  // Record after setNotFound() so the popup's requestUpdate() has kicked the render task —
  // the SD write below overlaps the e-ink refresh on the main task.
  LookupHistory::addWordIf(cachePath, lookupWord, LookupHistory::Status::NotFound, recordHistory_);
}

void DictionaryLookupController::showReadError() {
  nextIsSuggestion = false;
  state = LookupState::ReadError;
  owner.requestUpdate();
}

void DictionaryLookupController::progressCallback(void* ctx, int percent) {
  auto* self = static_cast<DictionaryLookupController*>(ctx);
  self->lookupProgress = percent;
  // Intentionally no requestUpdate() here — popup is a single static frame.
}

bool DictionaryLookupController::cancelCallback(void* ctx) {
  return static_cast<DictionaryLookupController*>(ctx)->lookupCancelRequested;
}

void DictionaryLookupController::runLookup() {
  DictLookupCallbacks cbs;
  cbs.ctx = this;
  cbs.onProgress = &DictionaryLookupController::progressCallback;
  cbs.shouldCancel = &DictionaryLookupController::cancelCallback;
  const std::string dictionaryPath = Dictionary::readDictPath(cachePath.c_str());
  const auto search = [&](const std::string& path) {
    if (searchingAltForms_) {
      foundLocation = Dictionary::resolveAltFormIn(path, lookupWord, cbs);
    } else {
      if (path != preparedQuickIndexPath && Dictionary::prepareQuickIndexIn(path, cbs)) preparedQuickIndexPath = path;
      if (lookupCancelRequested) return;
      foundLocation = Dictionary::locateWithStemVariantsIn(path, lookupWord, &lookupMatchedStem, cbs);
      if (!foundLocation.found && !foundLocation.readError && shouldOfferAltForms_ && !hasAltForms_)
        hasAltForms_ = Dictionary::hasAltFormsAt(path);
    }
  };
  search(dictionaryPath);
  if (allowFallback_ && !dictionaryPath.empty() && !foundLocation.found && !foundLocation.readError &&
      !lookupCancelRequested) {
    DictionaryRegistry installed;
    if (!installed.scan(cbs)) lookupReadError = true;
    for (const auto& entry : installed.getEntries()) {
      if (lookupCancelRequested) break;
      if (entry.basePath == dictionaryPath) continue;
      search(entry.basePath);
      if (foundLocation.found) break;
      // A damaged secondary dictionary must not hide a match in a later one.
      if (foundLocation.readError) lookupReadError = true;
    }
  }
  lookupReadError = lookupReadError || foundLocation.readError;
  lookupCancelled = lookupCancelRequested.load();
  lookupDone = true;
  logDictionaryLookupTaskEnd();
  // Don't call requestUpdate(true) here - it triggers an unnecessary e-ink refresh
  // of the word select activity before transitioning to the definition activity.
  // The main loop polls lookupDone every ~10ms, so response time is still fast.
}

bool DictionaryLookupController::shouldShowPopup() {
  if (csptEntryCountCached == UINT32_MAX) {
    csptEntryCountCached = Dictionary::readCsptEntryCount(cachePath.c_str());
  }
  return csptEntryCountCached == 0 || csptEntryCountCached > AUTO_POPUP_CSPT_ENTRY_THRESHOLD;
}
