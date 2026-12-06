#pragma once

#include <string>

#include "BookReadingStats.h"
#include "DailyReadingStats.h"
#include "GlobalReadingStats.h"

class GfxRenderer;
struct BookOrbitHomeReadingData;
class MappedInputManager;

namespace BookStatsTouchTarget {
constexpr int StartedDaysStat = 1;
constexpr int DateFieldBase = 10;
constexpr int DateFieldCount = 6;
constexpr int DateAdjustUp = 20;
constexpr int DateAdjustDown = 21;
constexpr int DateSave = 22;
constexpr int DateCancel = 23;
constexpr int SyncAll = 24;

constexpr int dateField(const int index) { return DateFieldBase + index; }
}  // namespace BookStatsTouchTarget

void renderPerBookStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput, const std::string& bookTitle,
                            const BookReadingStats& stats, float progressPercent, bool hasEstimatedTimeLeft,
                            uint32_t estimatedTimeLeftSeconds, bool showButtonHints, bool showEditButton,
                            bool showMoreButton);

// showSyncAction adds "Sync Reading Stats": Confirm on button devices, a header icon on touch.
void renderGlobalStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput, const char* screenTitle,
                           const GlobalReadingStats& stats, bool showButtonHints, bool showMoreButton,
                           const DailyReadingStats::Summary* daily = nullptr, bool showSyncAction = false,
                           const char* cardTitle = nullptr, const uint16_t* streakOverride = nullptr);

// The last 12 months, worked out exactly as Home's Year in reading tile: BookOrbit's record
// of every device when fromServer, this device's alone otherwise.
void renderYearStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput,
                         const BookOrbitHomeReadingData& year, bool fromServer, bool showButtonHints,
                         bool showMoreButton);

void renderNoRtcCombinedStatsPage(GfxRenderer& renderer, const MappedInputManager* mappedInput,
                                  const std::string& bookTitle, const BookReadingStats& bookStats,
                                  float progressPercent, bool hasEstimatedTimeLeft, uint32_t estimatedTimeLeftSeconds,
                                  const GlobalReadingStats& deviceStats, const GlobalReadingStats* allDevicesStats,
                                  bool showButtonHints, bool showSyncAction = false, bool showMoreButton = false);

void renderEditBookDatesPage(GfxRenderer& renderer, const MappedInputManager* mappedInput, const std::string& bookTitle,
                             const BookReadingStats& stats, int selectedField, bool showButtonHints);
