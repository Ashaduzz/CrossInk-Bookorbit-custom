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
using FigureSize = BookType::FigureSize;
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
    const bool known = device.charging || daysLeft(device) >= 0;
    return tiles.drawCell(tile, &icon_home_battery_24, percent, known ? outlook : tr(STR_BATTERY));
  }
  const Rect body = tiles.drawTile(tile, tr(STR_BATTERY), &icon_home_battery_24);
  constexpr int kBarHeight = 12;
  constexpr int kCaptionRoom = 21 + 8;
  const float level = static_cast<float>(device.batteryPercent) / 100.0f;
  if (at.rows < 2) {
    // The level's bar beside the figure.
    const int end = tiles.drawFigure(body, percent, outlook, FigureSize::Large);
    const int barX = size == Size::S4x1 ? body.x + body.width / 2 : end + 14;
    tiles.drawProgressBar(barX, body.y + body.height - kCaptionRoom - kBarHeight - 4, body.x + body.width - barX,
                          kBarHeight, level);
    return;
  }
  const int barY = body.y + body.height - kCaptionRoom - kBarHeight;
  tiles.drawFigure(Rect{body.x, body.y, body.width, barY - 12 - body.y}, percent, nullptr, FigureSize::Giant);
  tiles.drawProgressBar(body.x, barY, body.width, kBarHeight, level);
  tiles.drawCaption(body, outlook);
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
