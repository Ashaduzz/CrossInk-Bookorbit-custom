// How reading happens: sessions, their length, the pace and the days read.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "StatsFigures.h"
#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace {
using BookOrbitHomeStatsFigures::addActivity;
using BookOrbitHomeStatsFigures::drawFigures;
using BookOrbitHomeStatsFigures::Figures;

class ActivityWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void ActivityWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel& model = context.model;
  Figures figures;
  if (model.data.stats != nullptr) addActivity(model, figures);
  drawFigures(context, at, tr(STR_HOME_ACTIVITY), &icon_home_activity_24, figures);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::activity() {
  static constexpr ActivityWidget kWidget;
  return kWidget;
}
