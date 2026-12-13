#pragma once
#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <memory>
#include <string>

#include "../Activity.h"
#include "util/ButtonNavigator.h"
#include "util/DictionaryLookupController.h"
#include "util/SavedWords.h"

// My Words: every word looked up while reading, from any book, newest first, with the book it
// came from. Selecting one shows the start of its definition as saved at the lookup, without
// the dictionary; Confirm there looks it up in full. A long press on Confirm deletes a word.
// Opened from the Home's Words looked up widget.
class MyWordsActivity final : public Activity {
 public:
  explicit MyWordsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  using UiApp = freeink::ui::FreeInkApp<20, 4>;
  static constexpr freeink::ui::ActionId ACTION_ROW = 1;

  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);
  void reloadEntries();
  void openWord(int index);
  void showDeleteConfirmation(bool ignoreInitialConfirmRelease);
  void loopList();
  void loopDefinition();
  void renderDefinition();
  void loadDefinitionFont();
  void releaseDefinitionFont();

  // About 31 KB for the 300 words, on the heap for as long as the screen is open: the list
  // rows point into it. Fallible, so a tight heap shows an empty list instead of aborting.
  std::unique_ptr<SavedWords::Entry[]> entries;
  std::unique_ptr<freeink::ui::ListItem[]> uiItems;
  int count = 0;
  int selectedIndex = 0;
  // The definition being shown; empty while the list is.
  std::unique_ptr<char[]> definition;
  bool showingDefinition = false;
  // The Dictionary Font, when it is a .ttf face that draws on demand; 0 uses the UI font.
  int definitionFontId = 0;
  bool definitionFontTried = false;
  bool hasDictionary = false;

  const std::string noBookCachePath;  // the controller keeps a reference: no per-book dictionary
  DictionaryLookupController controller;
  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  bool uiReady = false;
  int visibleRows = 1;
  int topIndex = 0;

  bool skipLoopDelay() override { return controller.skipLoopDelay(); }
};
