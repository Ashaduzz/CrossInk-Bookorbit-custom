#!/usr/bin/env python3
"""Run the production Wi-Fi at Home and sleep-sync joins against a fake Wi-Fi driver.

The fake keeps what the Arduino core does and the simulator's stub does not: begin() leaves
WiFi.status() as the attempt before it left it, a missed network is retried by the driver
itself, a busy driver refuses begin() and scans, and "idle" means joined without an address.
This checks the join logic, not the radio.
"""

from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]

WIFI_H = r'''
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
using std::size_t;
struct String : std::string {
  using std::string::string;
  String(const std::string& s) : std::string(s) {}
};
inline size_t testStrlcpy(char* out, const char* in, size_t size) {
  snprintf(out, size, "%s", in);
  return strlen(in);
}
#define strlcpy testStrlcpy
struct IPAddress {
  uint32_t v = 0;
  IPAddress() = default;
  IPAddress(int a, int b, int c, int d) : v(a | b << 8 | c << 16 | d << 24) {}
  bool operator!=(const IPAddress& o) const { return v != o.v; }
  String toString() const { return "ip"; }
};
enum wl_status_t { WL_IDLE_STATUS = 0, WL_NO_SSID_AVAIL = 1, WL_CONNECTED = 3, WL_CONNECT_FAILED = 4,
                   WL_CONNECTION_LOST = 5, WL_DISCONNECTED = 6, WL_STOPPED = 254 };
enum { WIFI_OFF = 0, WIFI_STA = 1, WIFI_MODE_STA = 1 };
enum { WIFI_FAST_SCAN, WIFI_ALL_CHANNEL_SCAN };
enum { WIFI_CONNECT_AP_BY_SIGNAL };
constexpr int WIFI_SCAN_RUNNING = -1, WIFI_SCAN_FAILED = -2;
enum WiFiEvent_t { ARDUINO_EVENT_WIFI_STA_DISCONNECTED };
struct WiFiEventInfo_t { struct { uint8_t reason; } wifi_sta_disconnected; };

extern unsigned long now;
inline unsigned long millis() { return now; }
void delay(unsigned long ms);

// What the air does with one attempt.
enum class Air { Missed, Joins, SlowAddress, Silent };
struct FakeWifi {
  std::vector<Air> air;               // one per begin(), the last one repeats
  std::vector<std::string> visible;   // what a scan sees
  std::vector<std::string> begins;    // "ssid" or "ssid/fast"
  int scans = 0, refused = 0, mode_ = WIFI_OFF;
  bool stuckRetry = false;            // the driver's own retry outlives the first disconnect
  wl_status_t status_ = WL_STOPPED;
  std::string ssid;
  bool connecting = false;
  unsigned long startedAt = 0, scanAt = 0;
  Air current = Air::Silent;
  std::function<void(WiFiEvent_t, WiFiEventInfo_t)> handler;
  struct { FakeWifi* w; void _setStatus(wl_status_t s) { w->status_ = s; } } STA{this};

  void step() {
    if (!connecting) return;
    const unsigned long t = now - startedAt;
    if (current == Air::Missed && t >= 500) {
      status_ = WL_NO_SSID_AVAIL;
      if (handler) handler(ARDUINO_EVENT_WIFI_STA_DISCONNECTED, {{201}});
      startedAt = now;  // the core's handler reconnects at once
    } else if (current == Air::Joins && t >= 800) {
      status_ = WL_CONNECTED;
      connecting = false;
    } else if (current == Air::SlowAddress && t >= 11000) {
      status_ = WL_CONNECTED;
      connecting = false;
    } else if (current == Air::SlowAddress && t >= 900) {
      status_ = WL_IDLE_STATUS;
    }
  }
  wl_status_t status() const { return status_; }
  wl_status_t begin(const char* name, const char* = nullptr, int channel = 0, const uint8_t* = nullptr, bool = true) {
    if (connecting) { ++refused; return WL_CONNECT_FAILED; }
    current = air[std::min(begins.size(), air.size() - 1)];
    begins.push_back(std::string(name) + (channel ? "/fast" : ""));
    ssid = name;
    connecting = true;
    startedAt = now;
    return status_;
  }
  bool disconnect(bool = false, bool = false, unsigned long = 0) {
    if (stuckRetry) { stuckRetry = false; return true; }
    connecting = false;
    if (status_ == WL_CONNECTED) status_ = WL_DISCONNECTED;
    return true;
  }
  int scanNetworks(bool) {
    if (connecting) { ++refused; return WIFI_SCAN_FAILED; }
    ++scans; scanAt = now;
    return WIFI_SCAN_RUNNING;
  }
  int scanComplete() const { return now - scanAt < 2000 ? WIFI_SCAN_RUNNING : static_cast<int>(visible.size()); }
  void scanDelete() {}
  String SSID(int i) const { return visible[i]; }
  int RSSI(int i) const { return -50 - i; }
  String SSID() const { return ssid; }
  int RSSI() const { return -50; }
  int channel() const { return 6; }
  const uint8_t* BSSID() const { static const uint8_t b[6] = {1, 2, 3, 4, 5, 6}; return b; }
  IPAddress localIP() const { return status_ == WL_CONNECTED ? IPAddress(1, 2, 3, 4) : IPAddress(); }
  int getMode() const { return mode_; }
  bool mode(int m) {
    if (m != mode_) status_ = m == WIFI_OFF ? WL_STOPPED : WL_DISCONNECTED;
    if (m == WIFI_OFF) connecting = false;
    mode_ = m;
    return true;
  }
  void persistent(bool) {}
  void macAddress(uint8_t*) {}
  void setHostname(const char*) {}
  void setScanMethod(int) {}
  void setSortMethod(int) {}
  template <class F> void onEvent(F f, WiFiEvent_t) { handler = f; }
};
extern FakeWifi WiFi;
inline void delay(unsigned long ms) { now += ms; WiFi.step(); }
'''

STUBS = {
    "Arduino.h": "#pragma once\n#include <WiFi.h>\nstruct FakeEsp { unsigned getFreeHeap() { return 200000; } "
                 "unsigned getMaxAllocHeap() { return 100000; } } inline ESP;\n",
    "Logging.h": "#pragma once\n#define LOG_INF(...) ((void)0)\n#define LOG_DBG(...) ((void)0)\n"
                 "#define LOG_ERR(...) ((void)0)\n",
    "HalPowerManager.h": "#pragma once\nstruct FakePower { void setPowerSaving(bool) {} } inline powerManager;\n",
    "HalStorage.h": r'''#pragma once
#include <cstring>
#include <map>
#include <string>
inline std::map<std::string, std::string> files;
struct HalFile {
  std::string* data = nullptr;
  int read(uint8_t* out, size_t n) { n = std::min(n, data->size()); memcpy(out, data->data(), n); return n; }
  size_t write(const uint8_t* in, size_t n) { data->append(reinterpret_cast<const char*>(in), n); return n; }
  void close() {}
};
struct FakeStorage {
  bool exists(const char* p) { return files.count(p); }
  void remove(const char* p) { files.erase(p); }
  bool openFileForRead(const char*, const char* p, HalFile& f) { f.data = &files[p]; return true; }
  bool openFileForWrite(const char*, const char* p, HalFile& f) { files[p].clear(); f.data = &files[p]; return true; }
} inline Storage;
''',
    "WifiCredentialStore.h": r'''#pragma once
#include <algorithm>
#include <optional>
#include <string>
#include <vector>
struct WifiCredential { std::string ssid, password; };
struct FakeStore {
  std::vector<std::string> saved{"home", "backup"};
  std::string last = "home";
  std::optional<WifiCredential> findCredential(const std::string& s) {
    if (!hasSavedCredential(s)) return std::nullopt;
    return WifiCredential{s, "password"};
  }
  bool hasSavedCredential(const std::string& s) { return std::count(saved.begin(), saved.end(), s) > 0; }
  size_t getCredentialCount() { return saved.size(); }
  std::string getLastConnectedSsid() { return last; }
  void setLastConnectedSsid(const std::string& s) { last = s; }
} inline WIFI_STORE;
''',
    "TrustedTime.h": "#pragma once\nnamespace trustedtime { inline void startSync() {} }\n",
    "BookOrbitCredentialStore.h": "#pragma once\nstruct FakeAccount { bool hasCredentials() { return false; } } "
                                  "inline BOOKORBIT_STORE;\n",
    "CrossPointSettings.h": "#pragma once\nstruct FakeSettings { bool wifiAtHome = true; } inline SETTINGS;\n",
    "HomeWebServer.h": "#pragma once\nnamespace HomeWebServer { inline void start() {} inline void stop() {} "
                       "inline void loop() {} inline bool isTransferInProgress() { return false; } }\n",
    "activities/Activity.h": "#pragma once\nstruct Activity { bool isReaderActivity() const { return false; } "
                             "bool allowsHomeWifi() const { return true; } };\n",
    "activities/ActivityManager.h": "#pragma once\nstruct FakeManager { int repaints = 0; bool home = true, reader = false; "
                                    "void requestUpdate() { ++repaints; } bool allowsHomeWifi() { return home; } "
                                    "bool isReaderActivity() { return reader; } } "
                                    "inline activityManager;\n",
    "activities/reader/bookorbit/BookOrbitRecentBooksSync.h":
        "#pragma once\n#include <string>\nclass GfxRenderer;\nnamespace BookOrbitRecentBooksSync { "
        "inline void pullBeforeOpening(GfxRenderer&, const std::string&) {} }\n",
}

CASES = r'''
#include <cassert>
#include <cstdio>
#include "Arduino.h"
#include "HalStorage.h"
#include "HomeWifi.h"
#include "SavedWifiConnect.h"
#include "WifiCredentialStore.h"
#include "activities/ActivityManager.h"
unsigned long now = 1000;
FakeWifi WiFi;
constexpr const char* HINT = "/.crosspoint/wifi_join_hint.bin";
constexpr const char* PROBLEM = "/.crosspoint/wifi_last_problem.txt";

// The main loop for `ms`, or until Wi-Fi at Home is connected.
bool run(unsigned long ms) {
  const unsigned long end = now + ms;
  while (now < end && !HomeWifi::isConnected()) { now += 20; WiFi.step(); HomeWifi::tick(); }
  return HomeWifi::isConnected();
}
void fresh(std::vector<Air> air, std::vector<std::string> visible) {
  HomeWifi::stop();
  WiFi.air = std::move(air);
  WiFi.visible = std::move(visible);
  WiFi.begins.clear();
  WiFi.scans = WiFi.refused = 0;
  WIFI_STORE.last = "home";
  HomeWifi::onUserInput();
}

int main() {
  // A first join, which also remembers the access point.
  fresh({Air::Joins}, {"home"});
  assert(run(5000) && files.count(HINT));

  // The router moved to another channel: the fast join misses it, and the full join right
  // after must be judged on its own outcome, not on the fast one's "network not found".
  fresh({Air::Missed, Air::Joins}, {"home"});
  assert(run(10000));
  assert((WiFi.begins == std::vector<std::string>{"home/fast", "home"}));

  // Two misses in a row: the scan sees the network, so it is joined in the same round.
  fresh({Air::Missed, Air::Missed, Air::Joins}, {"home"});
  assert(run(15000) && WiFi.begins.size() == 3 && WiFi.scans == 1);

  // The driver is still busy with its own retry: the refused join is made again.
  fresh({Air::Missed, Air::Joins}, {"home"});
  WiFi.stuckRetry = true;
  assert(run(15000));

  // A router slow to hand out an address (11 s) is waited for, not hung up on at 7 s.
  fresh({Air::SlowAddress}, {"home"});
  assert(run(16000) && WiFi.begins.size() == 1);

  // Silence is still given up on after 7 s.
  fresh({Air::Silent, Air::Joins}, {"home"});
  assert(!run(7000) && run(3000));

  // Another saved network takes over when the usual one is gone.
  fresh({Air::Missed, Air::Missed, Air::Joins}, {"cafe", "backup"});
  assert(run(15000) && WIFI_STORE.last == "backup");

  // Nothing in reach: the round ends, says why on the card, and does not hammer the radio.
  files.erase(PROBLEM);
  fresh({Air::Missed}, {"cafe"});
  assert(!run(20000));
  const size_t oneRound = WiFi.begins.size();
  assert(oneRound == 3 || oneRound == 2);
  assert(files[PROBLEM].find("No saved network joined\nhome: ") != std::string::npos);
  assert(files[PROBLEM].find("status 1, reason 201") != std::string::npos);
  // Left alone, the waits grow; a button press brings the wait back to 30 s.
  assert(!run(400000));
  const size_t idle = WiFi.begins.size();
  assert(idle <= oneRound * 5);
  WiFi.air = {Air::Joins};
  HomeWifi::onUserInput();
  assert(run(31000));

  // The connection drops and the driver's own access point stays silent: a new round
  // starts after 10 s, with no 30 s wait on top.
  WiFi.status_ = WL_DISCONNECTED;
  WiFi.begins.clear();
  now += 20;
  HomeWifi::tick();
  assert(!HomeWifi::isConnected());
  assert(run(13000));

  // The status bar's icon stays on a screen that takes the radio over, and each change of
  // the connection repaints that screen once. A book's page is never repainted for it.
  HomeWifi::tick();
  activityManager.home = false;
  activityManager.repaints = 0;
  HomeWifi::tick();
  HomeWifi::tick();
  assert(HomeWifi::showsIcon() && !HomeWifi::isConnected() && activityManager.repaints == 0);
  WiFi.status_ = WL_DISCONNECTED;
  HomeWifi::tick();
  HomeWifi::tick();
  assert(!HomeWifi::showsIcon() && activityManager.repaints == 1);
  activityManager.reader = true;
  WiFi.status_ = WL_CONNECTED;
  HomeWifi::tick();
  assert(activityManager.repaints == 1);
  activityManager.home = true;
  activityManager.reader = false;

  // The sleep sync's blocking join takes the same road.
  HomeWifi::stop();
  fresh({Air::Missed, Air::Missed, Air::Joins}, {"home"});
  assert(SavedWifiConnect::connect([] { return false; }));
  // A wake press during a fast join keeps the remembered access point.
  SavedWifiConnect::disconnect();
  assert(files.count(HINT));
  WiFi.air = {Air::Silent};
  assert(!SavedWifiConnect::connect([] { return true; }));
  assert(files.count(HINT));
  puts("PASS");
}
'''


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="little-library-wifi-") as tmp:
        root = Path(tmp)
        for name in ("SavedWifiConnect.cpp", "SavedWifiConnect.h", "HomeWifi.cpp", "HomeWifi.h", "WifiUtils.h"):
            shutil.copy(ROOT / "src/network" / name, root / name)
        for name, text in {"WiFi.h": WIFI_H, "cases.cpp": CASES, **STUBS}.items():
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        executable = root / "test"
        subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Wno-unused-function", "-fsanitize=address,undefined", "-include", "WiFi.h",
                        f"-I{root}", str(root / "cases.cpp"), str(root / "HomeWifi.cpp"),
                        str(root / "SavedWifiConnect.cpp"), "-o", str(executable)], check=True)
        subprocess.run([str(executable)], check=True)
    print("PASS: background Wi-Fi joins: stale status, busy driver, slow address, retries, report, icon")


if __name__ == "__main__":
    main()
