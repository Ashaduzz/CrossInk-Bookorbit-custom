// The battery: its level, and about how many days it lasts at the recent drain.
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;

// Below six hours measured, a rate is mostly rounding: the battery reads in whole percents
// (the same floor as Battery Use's asleep figure).
constexpr uint32_t kMinMeasuredSeconds = 6u * 60u * 60u;

// About how many days the level left lasts, at the drain Battery Use measured over the
// recent asleep, awake and sync intervals together; -1 without enough of them.
int daysLeft(const BookOrbitHomeModel::Device& device) {
  if (!device.hasUsage) return -1;
  const BatteryUsage::Summary& usage = device.usage;
  const uint64_t seconds = static_cast<uint64_t>(usage.asleepSeconds) + usage.awakeSeconds;
  const uint64_t drop = static_cast<uint64_t>(usage.asleepDrop) + usage.awakeDrop + usage.syncDrop;
  if (seconds < kMinMeasuredSeconds || drop == 0) return -1;
  // percent / (drop per day), rounded down: a promise of a day more than it lasts is worse.
  return static_cast<int>(static_cast<uint64_t>(device.batteryPercent) * seconds / (drop * 24u * 60u * 60u));
}

// "About 12 days left", "Charging", or nothing to say yet.
const char* formatOutlook(const BookOrbitHomeModel::Device& device, char* out, const size_t outSize) {
  if (device.charging) return tr(STR_HOME_CHARGING);
  const int days = daysLeft(device);
  if (days < 0) return tr(STR_BATTERY_NOT_ENOUGH_DATA);
  snprintf(out, outSize, tr(STR_HOME_DAYS_LEFT_FORMAT), static_cast<unsigned>(days));
  return out;
}

class BatteryWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void BatteryWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel::Device& device = context.model.device;
  char percent[8];
  snprintf(percent, sizeof(percent), "%u%%", static_cast<unsigned>(device.batteryPercent));
  char outlookText[32];
  const char* outlook = formatOutlook(device, outlookText, sizeof(outlookText));
  const Size size = at.size();
  if (size == Size::S1x1) {
    const int days = daysLeft(device);
    char caption[24];
    if (!device.charging && days >= 0) {
      snprintf(caption, sizeof(caption), tr(STR_HOME_DAYS_LEFT_FORMAT), static_cast<unsigned>(days));
    }
    return tiles.drawCell(tile, &icon_home_battery_24, percent, nullptr,
                          device.charging ? tr(STR_HOME_CHARGING)
                          : days >= 0     ? caption
                                          : tr(STR_BATTERY));
  }
  tiles.drawTileHeader(tile, tr(STR_BATTERY), &icon_home_battery_24);
  const bool tall = at.rows >= 2;
  tiles.drawBigValue(tile, percent, nullptr, tall ? 40 : BookOrbitHomeTiles::kBigValueTop);
  tiles.drawTileFooter(tile, outlook);
  if (size == Size::S2x1) return;
  // A bar of the level: beside the number in a band, across the tile under it otherwise.
  constexpr int kBarHeight = 14;
  const float level = static_cast<float>(device.batteryPercent) / 100.0f;
  if (!tall) {
    const int x = tile.x + tile.width / 2;
    tiles.drawProgressBar(x, tile.y + 46, tile.x + tile.width - kPad - x, kBarHeight, level);
    return;
  }
  tiles.drawProgressBar(tile.x + kPad, tile.y + tile.height - 26 - 14 - kBarHeight, tile.width - 2 * kPad, kBarHeight,
                        level);
}

void BatteryWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                             BookOrbitHomeStops& stops) const {
  stops.add(at.rect, kTileRadius, kRingOutset, Action::OpenBatteryUse);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::battery() {
  static constexpr BatteryWidget kWidget;
  return kWidget;
}
