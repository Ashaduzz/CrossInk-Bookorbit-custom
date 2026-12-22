#pragma once

#include "AppCapabilities.h"

#if CROSSINK_APP_SLEEP_SYNC_REPEAT

#include <cstdint>

/**
 * How the last sleep sync went, for Settings > BookOrbit Sync. The sync runs behind the sleep
 * screen, so without this row one that never reaches the server looks like one that works.
 * Kept in /.crosspoint/bookorbit_last_sleep_sync.txt as "BOLS1 <UTC epoch> <outcome>\n".
 * X4 Classic, with Sync While Asleep, which also asks here whether to try again soon.
 */
namespace LastSleepSync {

// Saved by number: append only.
enum class Outcome : uint8_t {
  None = 0,     // no sleep sync yet
  Done,         // the open book reached the server
  NoWifi,       // no saved network answered
  Failed,       // the server did not take the open book's sync
  Interrupted,  // the device was woken before the open book was through
  Count
};

struct Report {
  Outcome outcome = Outcome::None;
  int64_t epoch = 0;  // UTC; 0 when the clock was not set
};

void record(Outcome outcome);
Report read();
// True once this boot recorded a sync the network or the server failed.
bool worthRetryingSoon();

}  // namespace LastSleepSync

#endif
