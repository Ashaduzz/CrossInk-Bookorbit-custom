// Shortcuts: Search, Settings, File Transfer and Sleep, each a stop of its own.
#include <GfxRenderer.h>
#include <I18n.h>

#include "components/UiAppHelpers.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kPad;

struct Shortcut {
  const freeink::Icon* icon;
  StrId label;
  Action action;
};

constexpr int kCount = 4;
const Shortcut kShortcuts[kCount] = {
    {&icon_home_search_24, StrId::STR_SEARCH, Action::OpenSearch},
    {&icon_home_settings_24, StrId::STR_SETTINGS_TITLE, Action::OpenSettings},
    {&icon_home_transfer_24, StrId::STR_FILE_TRANSFER, Action::OpenFileTransfer},
    {&icon_home_sleep_24, StrId::STR_SLEEP, Action::Sleep},
};

// Four across in a row of tiles, two by two otherwise. Labels only where there is room
// under the icons: not in a single cell, nor in a short band of four.
int columnsFor(const BookOrbitHomeTile& at) { return at.columns >= 2 && at.rows == 1 ? 4 : 2; }
bool labelled(const BookOrbitHomeTile& at) { return at.size() != Size::S1x1 && at.size() != Size::S2x1; }

// The shortcut's square inside the tile.
Rect shortcutRect(const BookOrbitHomeTile& at, const int index) {
  const Rect& tile = at.rect;
  const int columns = columnsFor(at);
  const int rows = kCount / columns;
  constexpr int kInset = 4;
  const int width = (tile.width - 2 * kInset) / columns;
  const int height = (tile.height - 2 * kInset) / rows;
  return Rect{tile.x + kInset + (index % columns) * width, tile.y + kInset + (index / columns) * height, width, height};
}

class ShortcutsWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void ShortcutsWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  tiles.drawTileFrame(at.rect);
  const bool withLabels = labelled(at);
  const int lineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  for (int i = 0; i < kCount; i++) {
    const Rect cell = shortcutRect(at, i);
    const int contentHeight = kIconSize + (withLabels ? 6 + lineHeight : 0);
    const int top = cell.y + (cell.height - contentHeight) / 2;
    drawLucideIcon(renderer, *kShortcuts[i].icon, cell.x + (cell.width - kIconSize) / 2, top);
    if (!withLabels) continue;
    const char* label = I18N.get(kShortcuts[i].label);
    const std::string fitted = renderer.truncatedText(SMALL_FONT_ID, label, cell.width - kPad);
    const int width = renderer.getTextWidth(SMALL_FONT_ID, fitted.c_str());
    renderer.drawText(SMALL_FONT_ID, cell.x + (cell.width - width) / 2, top + kIconSize + 6, fitted.c_str());
  }
}

void ShortcutsWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  for (int i = 0; i < kCount; i++) stops.add(shortcutRect(at, i), 8, 0, kShortcuts[i].action);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::shortcuts() {
  static constexpr ShortcutsWidget kWidget;
  return kWidget;
}
