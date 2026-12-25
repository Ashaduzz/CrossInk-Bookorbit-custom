#pragma once

#include <WiFi.h>

#include <string>
#include <vector>

struct WifiCredential;

// Joins a saved Wi-Fi network with no UI. connect() blocks, for the BookOrbit sync that
// runs behind the sleep screen; HomeWifi drives the same steps from the main loop without
// blocking. WifiSelectionActivity does the same with its screens: the last network joined
// first, then the saved networks a scan finds, strongest first, that last network included.
namespace SavedWifiConnect {

// Polled while waiting on the radio; returning true abandons the attempt at once.
using StopCheck = bool (*)();

bool connect(StopCheck shouldStop);

// Takes the radio down, handing back the heap Wi-Fi holds.
void disconnect();

// The steps connect() is made of.

// Brings the radio up in station mode at full CPU speed, named LittleLibrary-<MAC>.
// Home drops the CPU to its idle speed after a second without input, and a radio
// started at that speed fails to join on the device. False on low memory.
bool startStation();
// Starts joining one saved network; poll WiFi.status() for the outcome, which never is the
// one the attempt before it left behind. When the network
// was joined before, it goes straight to the channel and access point it answered on
// (see noteJoinResult()), skipping the all-channel scan: about 1 to 2 s per join.
void beginJoin(const WifiCredential& credential);
// True once a join has had long enough: 7 s, or 15 s when the access point has let the
// reader in and only the router's address is still missing.
bool joinTimedOut(wl_status_t status, unsigned long elapsedMs);
// Tells the fast join how the last beginJoin() went; call it before WiFi.disconnect(), which
// changes the status it notes. A join remembers its channel and
// access point (in /.crosspoint/wifi_join_hint.bin, written only when they change). A
// failed fast join forgets them, so the next beginJoin() scans every channel again.
// Returns true when that failed join was a fast one, so it is worth trying again at once.
bool noteJoinResult(bool joined);
// A status that means this join will not succeed, so the next network can be tried.
bool isJoinFailure(wl_status_t status);
// Starts a scan of every channel; poll WiFi.scanComplete(). False when it did not start.
bool startScan();
// The networks to try once the last one joined did not answer: from a finished scan of
// `found` networks (0 or less when it failed), the saved ones, strongest first. The last
// network is among them, at the end when the scan did not see it (a hidden network never
// shows): its first join after the radio starts sometimes times out on the device. Frees the
// scan results.
void networksToTry(int found, std::vector<std::string>& out);
// Writes why a whole round joined nothing, with how each attempt since startStation() went,
// to /.crosspoint/wifi_last_problem.txt: the only trace of it without a serial log.
void saveProblem(const char* why);

}  // namespace SavedWifiConnect
