// Battery Use's figures: how fast the battery drains asleep, awake and per sleep sync.
#include <I18n.h>

#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "components/themes/bookorbit/widgets/stats/StatsFigures.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeStatsFigures::drawFigures;
using BookOrbitHomeStatsFigures::Figures;

// The floors Battery Use's screen keeps: below them a rate is mostly rounding.
constexpr uint32_t kMinAsleepSeconds = 6u * 60u * 60u;
constexpr uint32_t kMinAwakeSeconds = 30u * 60u;

// drop * scale / divisor as "1.4%", or "-" when there is not enough to say.
void formatRate(const bool enough, const uint32_t drop, const uint32_t divisor, const uint32_t scale, char* out,
                const size_t outSize) {
  if (!enough || divisor == 0) {
    snprintf(out, outSize, "-");
    return;
  }
  const auto tenths = static_cast<unsigned long>((static_cast<uint64_t>(drop) * scale * 10u + divisor / 2u) / divisor);
  snprintf(out, outSize, "%lu.%lu%%", tenths / 10u, tenths % 10u);
}

class BatteryUseWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void BatteryUseWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const BookOrbitHomeModel::Device& device = context.model.device;
  const BatteryUsage::Summary& usage = device.usage;
  Figures figures;
  formatRate(device.hasUsage && usage.asleepSeconds >= kMinAsleepSeconds, usage.asleepDrop, usage.asleepSeconds,
             24u * 60u * 60u, figures.add(tr(STR_HOME_PER_DAY_ASLEEP)), 16);
  formatRate(device.hasUsage && usage.awakeSeconds >= kMinAwakeSeconds, usage.awakeDrop, usage.awakeSeconds, 60u * 60u,
             figures.add(tr(STR_HOME_PER_HOUR_AWAKE)), 16);
  formatRate(device.hasUsage && usage.syncCount > 0, usage.syncDrop, usage.syncCount, 1u,
             figures.add(tr(STR_HOME_PER_SYNC)), 16);
  snprintf(figures.add(tr(STR_BATTERY)), 16, "%u%%", static_cast<unsigned>(device.batteryPercent));
  drawFigures(context, at, tr(STR_BATTERY_USE), &icon_home_battery_24, figures);
}

void BatteryUseWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                                BookOrbitHomeStops& stops) const {
  stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenBatteryUse);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::batteryUse() {
  static constexpr BatteryUseWidget kWidget;
  return kWidget;
}
