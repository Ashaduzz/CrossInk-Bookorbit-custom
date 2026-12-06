// Downloads: what Download Missing Books did in its last pass, and why it stopped.
#include <I18n.h>

#include <cstdio>

#include "components/icons/bookOrbitHomeIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using StopReason = BookOrbitAutoDownload::StopReason;
using BookOrbitHomeLayout::kPad;

const char* reasonText(const StopReason reason) {
  switch (reason) {
    case StopReason::Done:
    case StopReason::Count:
      break;
    case StopReason::ListingFailed:
      return tr(STR_HOME_STOPPED_LISTING);
    case StopReason::WakePress:
      return tr(STR_HOME_STOPPED_WAKE);
    case StopReason::BatteryLow:
      return tr(STR_HOME_STOPPED_BATTERY);
    case StopReason::HeapLow:
      return tr(STR_HOME_STOPPED_MEMORY);
    case StopReason::CardFull:
      return tr(STR_HOME_STOPPED_CARD);
  }
  return tr(STR_HOME_ALL_DOWNLOADED);
}

// "Yesterday": when it ran, as far as the clock knows; empty when it does not.
void formatWhen(const BookOrbitHomeModel& model, char* out, const size_t outSize) {
  const BookOrbitAutoDownload::LastPass& pass = model.downloads;
  out[0] = '\0';
  if (!model.hasToday || !pass.day.isValid()) return;
  const uint32_t today = readingStatsDayIndex(model.today.date);
  const uint32_t ran = readingStatsDayIndex(pass.day);
  const uint32_t days = today > ran ? today - ran : 0;
  if (days == 0) {
    snprintf(out, outSize, "%s", tr(STR_HOME_TODAY));
  } else if (days == 1) {
    snprintf(out, outSize, "%s", tr(STR_HOME_YESTERDAY));
  } else {
    snprintf(out, outSize, tr(STR_HOME_DAYS_AGO_FORMAT), static_cast<unsigned>(days));
  }
}

class DownloadsWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void DownloadsWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitAutoDownload::LastPass& pass = model.downloads;
  const BookOrbitAutoDownload::Summary& summary = pass.summary;
  const bool shown = model.autoDownload && pass.known;
  char got[12] = "-";
  char left[12] = "-";
  char listed[12] = "-";
  if (shown) {
    snprintf(got, sizeof(got), "%u", static_cast<unsigned>(summary.downloaded));
    // A pass cut short never looked at the rest of the library.
    snprintf(left, sizeof(left), summary.complete ? "%u" : "%u+", static_cast<unsigned>(summary.left));
    snprintf(listed, sizeof(listed), "%u", static_cast<unsigned>(summary.listed));
  }
  if (at.size() == Size::S1x1) return tiles.drawCell(tile, &icon_home_download_24, got, nullptr, tr(STR_HOME_NEW));
  tiles.drawTileHeader(tile, tr(STR_HOME_DOWNLOADS), &icon_home_download_24);
  if (!shown) {
    const char* why = model.autoDownload ? tr(STR_HOME_NO_PASS_YET) : tr(STR_HOME_DOWNLOADS_OFF);
    return tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, tile.y + 44, why, tile.width - 2 * kPad);
  }
  const char* values[] = {got, left, listed};
  const char* labels[] = {tr(STR_HOME_GOT), tr(STR_HOME_LEFT_TO_GET), tr(STR_HOME_IN_LIBRARY)};
  const bool tall = at.rows >= 2;
  const int valueY = tile.y + (tall ? 44 : 30);
  // A tile two cells wide has room for what came down and what is left.
  tiles.drawMetricColumns(tile, valueY, valueY, valueY + 44, values, labels, at.columns >= 4 ? 3 : 2);
  if (!tall) return;
  // How the pass ended, over when it ran.
  char when[24];
  formatWhen(model, when, sizeof(when));
  const bool dated = when[0] != '\0';
  const int reasonY = tile.y + tile.height - (dated ? 26 + 22 : 26);
  tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, reasonY, reasonText(summary.reason), tile.width - 2 * kPad);
  if (dated) tiles.drawTileFooter(tile, when);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::downloads() {
  static constexpr DownloadsWidget kWidget;
  return kWidget;
}
