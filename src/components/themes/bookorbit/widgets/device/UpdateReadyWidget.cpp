// The firmware: the build installed, and a newer one when the sleep sync's quiet check
// found it. Selecting it opens Check for Updates, which asks before installing.
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

class UpdateReadyWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void UpdateReadyWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel::Device& device = context.model.device;
  const bool ready = device.readyBuild > 0;
  // The newer build once one waits, else the one installed; a hand-built one has no number.
  const int build = ready ? device.readyBuild : device.runningBuild;
  char number[12];
  snprintf(number, sizeof(number), "%d", build);
  // A cell's caption has room for a word or two.
  if (at.size() == Size::S1x1) {
    return tiles.drawCell(tile, &icon_home_download_24, build > 0 ? number : nullptr,
                          ready ? tr(STR_HOME_NEW_BUILD) : tr(STR_HOME_UPDATES));
  }
  const Rect body = tiles.drawTile(tile, tr(STR_HOME_UPDATES), &icon_home_download_24);
  const char* status = ready ? tr(STR_HOME_UPDATE_READY) : tr(STR_CHECK_UPDATES);
  if (build <= 0) return tiles.drawNote(body, status);
  tiles.drawFigure(body, number, ready ? status : tr(STR_HOME_INSTALLED_BUILD),
                   at.rows >= 2 ? BookType::FigureSize::Giant : BookType::FigureSize::Large);
}

void UpdateReadyWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                                 BookOrbitHomeStops& stops) const {
  stops.add(at.rect, kTileRadius, kRingOutset, Action::CheckForUpdates);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::updateReady() {
  static constexpr UpdateReadyWidget kWidget;
  return kWidget;
}
