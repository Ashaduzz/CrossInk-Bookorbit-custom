#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"

class DNSServer;
class WebServer;

// Set Up Wi-Fi from Phone: the reader gives a phone the Wi-Fi password to type, instead
// of the on-screen keyboard.
//
// It scans for networks, then starts its hotspot (CrossPoint-Reader) with a one-time
// password and shows it as a Wi-Fi QR code. A phone that joins is sent to a small setup
// page (captive-portal DNS, like hotel Wi-Fi): it lists the networks the scan found and
// posts a name and password back. The reader joins that network while the hotspot stays
// up (AP+STA), so the page can say whether the password worked. A network it joins is
// saved and becomes the last one joined; the activity then finishes with a WifiResult
// and leaves the station connected for the caller, like WifiSelectionActivity.
//
// Opened from the Wi-Fi network list (WifiSelectionActivity) and from File Transfer.
class WifiPhoneSetupActivity final : public Activity {
 public:
  enum class Stage : uint8_t { Scanning, Waiting, Joining, JoinFailed, Joined, StartFailed };

  WifiPhoneSetupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~WifiPhoneSetupActivity() override;

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return true; }
  bool skipLoopDelay() override { return server != nullptr; }

 private:
  struct Network {
    char ssid[33];
    int8_t rssi;
    bool open;
  };
  enum class JoinError : uint8_t { None, NotFound, Refused };

  // Shown on the page; more would push the form off a phone screen.
  static constexpr size_t MAX_NETWORKS = 20;

  Stage stage = Stage::Scanning;
  JoinError joinError = JoinError::None;
  std::vector<Network> networks;
  std::unique_ptr<DNSServer> dns;
  std::unique_ptr<WebServer> server;

  char hotspotPassword[9] = {};
  char hotspotIp[16] = {};
  uint8_t hotspotChannel = 1;
  // The network being joined (or last tried) and its password.
  std::string joinSsid;
  std::string joinPassword;
  std::string joinedIp;
  unsigned long joinStartedAt = 0;
  unsigned long joinedAt = 0;
  // The page has read the Joined status, so the hotspot can go.
  bool phoneSawJoined = false;
  bool succeeded = false;

  void startScan();
  void finishScan(int found);
  bool startHotspot();
  void stopHotspot();
  void registerRoutes();
  void handleJoin();
  void handleStatus();
  void handleNetworks();
  void pollJoin();
  void complete(bool joined);

  void renderSetup() const;
  void renderMessage(const char* title, const char* detail) const;
};
