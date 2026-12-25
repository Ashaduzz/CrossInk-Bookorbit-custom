#include "SavedWifiConnect.h"

#include <Arduino.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <Logging.h>
#include <WiFi.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iterator>
#include <string>
#include <vector>

#include "WifiCredentialStore.h"
#include "WifiUtils.h"

namespace {
// Where the last network answered: its SSID, access point and channel. Read once per
// boot, rewritten only when a join lands somewhere else (a new router or channel).
struct JoinHint {
  static constexpr uint32_t MAGIC = 0x31484A57;  // "WJH1"
  uint32_t magic = 0;
  char ssid[33] = {};
  uint8_t bssid[6] = {};
  uint8_t channel = 0;
};
constexpr const char* JOIN_HINT_PATH = "/.crosspoint/wifi_join_hint.bin";
JoinHint joinHint;
bool joinHintLoaded = false;
bool lastJoinWasFast = false;

JoinHint& loadedJoinHint() {
  if (joinHintLoaded) return joinHint;
  joinHintLoaded = true;
  HalFile file;
  if (Storage.exists(JOIN_HINT_PATH) && Storage.openFileForRead("WIFI", JOIN_HINT_PATH, file)) {
    JoinHint read;
    if (file.read(reinterpret_cast<uint8_t*>(&read), sizeof(read)) == static_cast<int>(sizeof(read)) &&
        read.magic == JoinHint::MAGIC && read.channel > 0 && read.ssid[sizeof(read.ssid) - 1] == '\0') {
      joinHint = read;
    }
    file.close();
  }
  return joinHint;
}

void saveJoinHint() {
  HalFile file;
  if (!Storage.openFileForWrite("WIFI", JOIN_HINT_PATH, file)) {
    LOG_ERR("WIFI", "Could not save the fast-join hint");
    return;
  }
  const size_t written = file.write(reinterpret_cast<const uint8_t*>(&joinHint), sizeof(joinHint));
  file.close();
  if (written != sizeof(joinHint)) LOG_ERR("WIFI", "Fast-join hint write came up short");
}

void forgetJoinHint() {
  joinHint = JoinHint{};
  if (Storage.exists(JOIN_HINT_PATH)) Storage.remove(JOIN_HINT_PATH);
}

constexpr const char* PROBLEM_PATH = "/.crosspoint/wifi_last_problem.txt";
// One line per attempt of this round, for saveProblem(). A round makes a handful.
char attempts[512] = {};
size_t attemptsLength = 0;
std::string attemptSsid;
unsigned long attemptStartedAt = 0;

#ifndef SIMULATOR
// Why the driver last gave up: far more telling than WiFi.status(), which folds most
// reasons into "disconnected". Set on the Wi-Fi event task.
std::atomic<uint8_t> lastDisconnectReason{0};

void watchDisconnectReasons() {
  static bool watching = false;
  if (watching) return;
  watching = true;
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) { lastDisconnectReason = info.wifi_sta_disconnected.reason; },
               ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
}
#endif

void noteFailedAttempt(const bool fast) {
  int reason = 0;
#ifndef SIMULATOR
  reason = lastDisconnectReason;
#endif
  const int written =
      snprintf(attempts + attemptsLength, sizeof(attempts) - attemptsLength, "%s: %s, status %d, reason %d, %lu ms\n",
               attemptSsid.c_str(), fast ? "fast join" : "full join", static_cast<int>(WiFi.status()), reason,
               millis() - attemptStartedAt);
  if (written > 0) attemptsLength = std::min(attemptsLength + written, sizeof(attempts) - 1);
}

constexpr unsigned long JOIN_TIMEOUT_MS = 7000;
constexpr unsigned long ADDRESS_TIMEOUT_MS = 15000;
// WifiSelectionActivity's own figures: the heap below which bringing the Wi-Fi driver up
// panics inside the SDK.
constexpr uint32_t MIN_FREE_HEAP_TO_START_WIFI = 60U * 1024U;
constexpr uint32_t MIN_MAX_ALLOC_TO_START_WIFI = 24U * 1024U;
constexpr unsigned long SCAN_TIMEOUT_MS = 10000;
constexpr unsigned long POLL_MS = 50;
// What the driver needs to settle after a disconnect, before the next join or scan.
constexpr unsigned long SETTLE_MS = 100;

bool joinOnce(const WifiCredential& credential, const SavedWifiConnect::StopCheck shouldStop) {
  SavedWifiConnect::beginJoin(credential);

  const unsigned long start = millis();
  wl_status_t status = WiFi.status();
  while (!SavedWifiConnect::joinTimedOut(status, millis() - start) && !shouldStop()) {
    status = WiFi.status();
    if (status == WL_CONNECTED) {
      LOG_INF("WIFI", "Joined %s (rssi=%d, %lums)", credential.ssid.c_str(), WiFi.RSSI(), millis() - start);
      // Next time, the network that answered here is the first one tried.
      WIFI_STORE.setLastConnectedSsid(credential.ssid);
      SavedWifiConnect::noteJoinResult(true);
      return true;
    }
    if (SavedWifiConnect::isJoinFailure(status)) break;
    delay(POLL_MS);
  }
  if (shouldStop()) {
    LOG_INF("WIFI", "Stopped joining %s after %lums", credential.ssid.c_str(), millis() - start);
  } else {
    LOG_INF("WIFI", "Could not join %s (status=%d, %lums)", credential.ssid.c_str(), static_cast<int>(status),
            millis() - start);
  }
  return false;
}

// A fast join that fails (the router moved channel, or another access point answers
// now) is tried again at once the slow way.
bool join(const WifiCredential& credential, const SavedWifiConnect::StopCheck shouldStop) {
  while (!joinOnce(credential, shouldStop)) {
    // A wake press says nothing about the network: the remembered access point stays.
    const bool again = !shouldStop() && SavedWifiConnect::noteJoinResult(false);
    WiFi.disconnect();
    if (!again) return false;
    LOG_INF("WIFI", "Fast join of %s failed; scanning every channel", credential.ssid.c_str());
  }
  return true;
}

// How many networks a scan of every channel sees; negative when it failed or was stopped.
int scanNetworks(const SavedWifiConnect::StopCheck shouldStop) {
  if (!SavedWifiConnect::startScan()) return WIFI_SCAN_FAILED;
  const unsigned long start = millis();
  int found = WiFi.scanComplete();
  while (found == WIFI_SCAN_RUNNING) {
    if (shouldStop() || millis() - start >= SCAN_TIMEOUT_MS) {
      return WIFI_SCAN_FAILED;
    }
    delay(POLL_MS);
    found = WiFi.scanComplete();
  }
  if (found < 0) LOG_INF("WIFI", "Background scan failed (%d)", found);
  return found;
}
}  // namespace

bool SavedWifiConnect::connect(const StopCheck shouldStop) {
  if (WiFi.status() == WL_CONNECTED) return true;
  if (WIFI_STORE.getCredentialCount() == 0) {
    LOG_INF("WIFI", "No saved network to join in the background");
    return false;
  }
  if (!startStation()) return false;

  const std::string lastSsid = WIFI_STORE.getLastConnectedSsid();
  if (!lastSsid.empty()) {
    const auto credential = WIFI_STORE.findCredential(lastSsid);
    if (credential && join(*credential, shouldStop)) return true;
  }
  if (shouldStop()) return false;

  std::vector<std::string> candidates;
  networksToTry(scanNetworks(shouldStop), candidates);
  for (const std::string& ssid : candidates) {
    if (shouldStop()) return false;
    const auto credential = WIFI_STORE.findCredential(ssid);
    if (credential && join(*credential, shouldStop)) return true;
  }
  LOG_INF("WIFI", "No saved network joined in the background (%u tried)", static_cast<unsigned>(candidates.size()));
  if (!shouldStop()) saveProblem("Sleep sync joined no saved network");
  return false;
}

void SavedWifiConnect::disconnect() {
  // No SNTP stop here: syncSystemTimeFromNTP() releases the client before it returns.
  WiFi.disconnect(false);
  delay(100);
  WiFi.mode(WIFI_OFF);
  delay(100);
}

bool SavedWifiConnect::startStation() {
  attempts[0] = '\0';
  attemptsLength = 0;
  if (WiFi.getMode() == WIFI_OFF &&
      (ESP.getFreeHeap() < MIN_FREE_HEAP_TO_START_WIFI || ESP.getMaxAllocHeap() < MIN_MAX_ALLOC_TO_START_WIFI)) {
    LOG_ERR("WIFI", "Refusing to start WiFi on low memory: free=%u maxAlloc=%u", ESP.getFreeHeap(),
            ESP.getMaxAllocHeap());
    return false;
  }
  // Full CPU speed before the radio starts: setPowerSaving() keeps it there from now on
  // because Wi-Fi is up, but it cannot undo a radio already started slow.
  powerManager.setPowerSaving(false);

  WiFi.persistent(false);  // WifiCredentialStore owns the credentials; keep the SDK's NVS copy out of it
  if (!WiFi.mode(WIFI_STA)) {
    LOG_ERR("WIFI", "Failed to set station mode for a background join");
    return false;
  }
  // The name routers show, as WifiSelectionActivity sets it.
  uint8_t mac[6] = {};
  WiFi.macAddress(mac);
  char hostname[ROUTER_HOSTNAME_SIZE];
  formatRouterHostname(hostname, mac);
  WiFi.setHostname(hostname);
#ifndef SIMULATOR
  watchDisconnectReasons();
#endif
  return true;
}

void SavedWifiConnect::beginJoin(const WifiCredential& credential) {
  LOG_INF("WIFI", "Joining saved network %s in the background", credential.ssid.c_str());
  if (!WiFi.disconnect(false, false, 1000)) {
    LOG_DBG("WIFI", "Disconnect before begin timed out; continuing with begin");
  }
  delay(SETTLE_MS);
  const JoinHint& hint = loadedJoinHint();
  lastJoinWasFast = hint.magic == JoinHint::MAGIC && credential.ssid == hint.ssid;
  attemptSsid = credential.ssid;
  attemptStartedAt = millis();
#ifdef SIMULATOR
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  WiFi.begin(credential.ssid.c_str(), credential.password.c_str());
#else
  // begin() keeps the status of the attempt before it (STA.cpp only changes it on driver
  // events), so a "network not found" from that one would fail this one at its first poll.
  WiFi.STA._setStatus(WL_DISCONNECTED);
  lastDisconnectReason = 0;
  const char* password = credential.password.empty() ? nullptr : credential.password.c_str();
  const auto begin = [&] {
    if (lastJoinWasFast) {
      // Straight to the access point that answered last time, on its channel.
      LOG_DBG("WIFI", "Fast join on channel %u", static_cast<unsigned>(hint.channel));
      WiFi.setScanMethod(WIFI_FAST_SCAN);
      return WiFi.begin(credential.ssid.c_str(), password, hint.channel, hint.bssid, true);
    }
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    return WiFi.begin(credential.ssid.c_str(), password);
  };
  if (begin() == WL_CONNECT_FAILED) {
    // The driver refuses a new network while its own retry of the last one is under way.
    LOG_INF("WIFI", "The driver was busy; joining %s again", credential.ssid.c_str());
    WiFi.disconnect();
    delay(SETTLE_MS);
    if (begin() == WL_CONNECT_FAILED) WiFi.STA._setStatus(WL_CONNECT_FAILED);
  }
#endif
}

bool SavedWifiConnect::joinTimedOut(const wl_status_t status, const unsigned long elapsedMs) {
  // The core reports "idle" from the moment the access point lets the reader in until the
  // router hands out an address. Hanging up there only makes the router start over.
  return elapsedMs >= (status == WL_IDLE_STATUS ? ADDRESS_TIMEOUT_MS : JOIN_TIMEOUT_MS);
}

bool SavedWifiConnect::noteJoinResult(const bool joined) {
  const bool wasFast = lastJoinWasFast;
  lastJoinWasFast = false;
  if (!joined) {
    noteFailedAttempt(wasFast);
    if (wasFast) forgetJoinHint();
    return wasFast;
  }
  const int32_t channel = WiFi.channel();
  const uint8_t* bssid = WiFi.BSSID();
  const String ssid = WiFi.SSID();
  if (channel <= 0 || channel > 255 || bssid == nullptr || ssid.length() == 0 || ssid.length() >= 33) return false;
  JoinHint& hint = loadedJoinHint();
  if (hint.magic == JoinHint::MAGIC && hint.channel == channel && memcmp(hint.bssid, bssid, sizeof(hint.bssid)) == 0 &&
      strcmp(hint.ssid, ssid.c_str()) == 0) {
    return false;  // unchanged: no SD write
  }
  hint.magic = JoinHint::MAGIC;
  strlcpy(hint.ssid, ssid.c_str(), sizeof(hint.ssid));
  memcpy(hint.bssid, bssid, sizeof(hint.bssid));
  hint.channel = static_cast<uint8_t>(channel);
  saveJoinHint();
  return false;
}

bool SavedWifiConnect::isJoinFailure(const wl_status_t status) {
  if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL) return true;
#ifndef SIMULATOR
  return status == WL_CONNECTION_LOST;
#else
  return false;
#endif
}

bool SavedWifiConnect::startScan() {
  // The driver refuses to scan while it is still joining, its own retries included.
  for (int attempt = 0; attempt < 2; attempt++) {
    WiFi.disconnect();
    delay(SETTLE_MS);
    if (WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING) return true;
  }
  LOG_ERR("WIFI", "Background scan did not start");
  return false;
}

void SavedWifiConnect::saveProblem(const char* why) {
  HalFile file;
  if (!Storage.openFileForWrite("WIFI", PROBLEM_PATH, file)) {
    LOG_ERR("WIFI", "Could not save the Wi-Fi problem report");
    return;
  }
  char line[96];
  const time_t now = time(nullptr);
  struct tm utc = {};
  gmtime_r(&now, &utc);
  const int length = snprintf(line, sizeof(line), "%04d-%02d-%02d %02d:%02d UTC %s\n", utc.tm_year + 1900,
                              utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, why);
  file.write(reinterpret_cast<const uint8_t*>(line), std::min<size_t>(std::max(length, 0), sizeof(line) - 1));
  file.write(reinterpret_cast<const uint8_t*>(attempts), attemptsLength);
  file.close();
}

void SavedWifiConnect::networksToTry(const int found, std::vector<std::string>& out) {
  struct VisibleNetwork {
    std::string ssid;
    int32_t rssi;
  };
  std::vector<VisibleNetwork> visible;
  visible.reserve(WIFI_STORE.getCredentialCount());
  for (int i = 0; i < found; i++) {
    char ssid[33];
    strlcpy(ssid, WiFi.SSID(i).c_str(), sizeof(ssid));
    if (ssid[0] == '\0') continue;
    const int32_t rssi = WiFi.RSSI(i);
    const auto seen =
        std::find_if(visible.begin(), visible.end(), [&ssid](const VisibleNetwork& n) { return n.ssid == ssid; });
    if (seen != visible.end()) {
      seen->rssi = std::max(seen->rssi, rssi);
    } else if (WIFI_STORE.hasSavedCredential(ssid)) {
      visible.push_back({ssid, rssi});
    }
  }
  WiFi.scanDelete();
  std::sort(visible.begin(), visible.end(),
            [](const VisibleNetwork& a, const VisibleNetwork& b) { return a.rssi > b.rssi; });
  out.clear();
  out.reserve(visible.size() + 1);
  std::transform(visible.begin(), visible.end(), std::back_inserter(out),
                 [](VisibleNetwork& network) { return std::move(network.ssid); });
  std::string last = WIFI_STORE.getLastConnectedSsid();
  if (!last.empty() && std::find(out.begin(), out.end(), last) == out.end()) out.push_back(std::move(last));
}
