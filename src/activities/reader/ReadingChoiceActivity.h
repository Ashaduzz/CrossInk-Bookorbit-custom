#pragma once

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/BookReadingChoice.h"

// "How are you reading this book?": Reading, Rereading or Just Previewing, each with a line on
// what it means for BookOrbit. Shown before a book's first page on this reader, and from the
// reader menu's Reading Status row. The answer comes back as an OptionSelectionResult holding a
// BookReadingChoice::Mode; Back cancels.
class ReadingChoiceActivity final : public Activity {
 public:
  ReadingChoiceActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, BookReadingChoice::Mode current)
      : Activity("ReadingChoice", renderer, mappedInput), current(current) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool allowPowerAsConfirmInReaderMode() const override { return true; }

 private:
  BookReadingChoice::Mode current;
  OptionPopup popup;
};
