// The all-time records: reading time, pages, books finished, the best streak.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <utility>

#include "StatsFigures.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeStatsFigures::addActivity;
using BookOrbitHomeStatsFigures::addRecords;
using BookOrbitHomeStatsFigures::drawFigures;
using BookOrbitHomeStatsFigures::Figures;

class RecordsWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void RecordsWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel& model = context.model;
  Figures figures;
  if (model.data.stats != nullptr) {
    addRecords(model, figures);
    // Two cells show the time and the books finished; a full tile has room for the
    // activity's figures too.
    if (at.size() == Size::S2x1) {
      std::swap(figures.values[1], figures.values[2]);
      std::swap(figures.labels[1], figures.labels[2]);
    }
    if (at.size() == Size::S4x2) addActivity(model, figures);
  }
  drawFigures(context, at, tr(STR_HOME_RECORDS), &icon_home_trophy_24, figures);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::records() {
  static constexpr RecordsWidget kWidget;
  return kWidget;
}
