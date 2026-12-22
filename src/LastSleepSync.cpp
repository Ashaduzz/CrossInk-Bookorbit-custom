#include "LastSleepSync.h"

#if CROSSINK_APP_SLEEP_SYNC_REPEAT

#include <HalStorage.h>
#include <Logging.h>
#include <WallClock.h>

#include <cinttypes>
#include <cstdio>
#include <cstring>

namespace LastSleepSync {
namespace {
constexpr char PATH[] = "/.crosspoint/bookorbit_last_sleep_sync.txt";
Outcome recordedThisBoot = Outcome::None;
}  // namespace

void record(const Outcome outcome) {
  recordedThisBoot = outcome;
  uint32_t now = 0;
  if (!WallClock::now(now)) now = 0;
  char line[40];
  snprintf(line, sizeof(line), "BOLS1 %" PRIu32 " %u\n", now, static_cast<unsigned>(outcome));
  HalFile file;
  if (!Storage.openFileForWrite("BOLS", PATH, file)) return;  // logged by the storage layer
  const size_t length = strlen(line);
  if (file.write(line, length) != length) LOG_ERR("BOLS", "Short write on %s", PATH);
  file.close();
  LOG_INF("BOLS", "Last sleep sync: outcome=%u", static_cast<unsigned>(outcome));
}

Report read() {
  Report report;
  HalFile file;
  if (!Storage.exists(PATH) || !Storage.openFileForRead("BOLS", PATH, file)) return report;
  char line[40] = {};
  const int length = file.read(line, sizeof(line) - 1);
  file.close();
  uint32_t epoch = 0;
  unsigned outcome = 0;
  if (length <= 0 || sscanf(line, "BOLS1 %" SCNu32 " %u", &epoch, &outcome) != 2 ||
      outcome >= static_cast<unsigned>(Outcome::Count)) {
    LOG_ERR("BOLS", "Unreadable %s", PATH);
    return report;
  }
  report.outcome = static_cast<Outcome>(outcome);
  report.epoch = epoch;
  return report;
}

bool worthRetryingSoon() { return recordedThisBoot == Outcome::NoWifi || recordedThisBoot == Outcome::Failed; }

}  // namespace LastSleepSync

#endif
