#include "ReadingChoiceActivity.h"

#include <I18n.h>

#include <algorithm>
#include <iterator>
#include <vector>

namespace {
constexpr BookReadingChoice::Mode MODES[] = {BookReadingChoice::Mode::Reading, BookReadingChoice::Mode::Rereading,
                                             BookReadingChoice::Mode::Preview};
constexpr StrId LABELS[] = {StrId::STR_READING_CHOICE_READING, StrId::STR_READING_CHOICE_REREADING,
                            StrId::STR_READING_CHOICE_PREVIEW};
static_assert(std::size(MODES) == std::size(LABELS), "one label per mode");
}  // namespace

void ReadingChoiceActivity::onEnter() {
  Activity::onEnter();
  const auto* const found = std::find(std::begin(MODES), std::end(MODES), current);
  const int selected = found == std::end(MODES) ? 0 : static_cast<int>(std::distance(std::begin(MODES), found));
  popup.show(StrId::STR_READING_CHOICE_TITLE, LABELS, static_cast<int>(std::size(LABELS)), selected,
             [this](const int index) {
               ActivityResult picked;
               picked.data = OptionSelectionResult{static_cast<uint8_t>(MODES[index])};
               setResult(std::move(picked));
               finish();
             });
  popup.setOptionNotes({OptionPopup::Note(tr(STR_READING_CHOICE_READING), tr(STR_READING_CHOICE_READING_NOTE)),
                        OptionPopup::Note(tr(STR_READING_CHOICE_REREADING), tr(STR_READING_CHOICE_REREADING_NOTE)),
                        OptionPopup::Note(tr(STR_READING_CHOICE_PREVIEW), tr(STR_READING_CHOICE_PREVIEW_NOTE))});
  requestUpdate(true);
}

void ReadingChoiceActivity::loop() {
  if (popup.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  // Closed without an answer.
  ActivityResult cancelled;
  cancelled.isCancelled = true;
  setResult(std::move(cancelled));
  finish();
}

void ReadingChoiceActivity::render(RenderLock&&) {
  // On a blank page: the popup's size follows the highlighted option's note.
  renderer.clearScreen();
  popup.processRender(renderer, mappedInput);
}
