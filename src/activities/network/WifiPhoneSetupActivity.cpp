#include "WifiPhoneSetupActivity.h"

#include <ArduinoJson.h>
#include <DNSServer.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <WebServer.h>
#include <WiFi.h>

#include <algorithm>
#include <cstring>

#include "MappedInputManager.h"
#include "WifiCredentialStore.h"
#include "activities/ActivityResult.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/SavedWifiConnect.h"
#include "network/html/WifiSetupPageHtml.generated.h"
#include "util/QrUtils.h"

#ifndef SIMULATOR
#include <esp_idf_version.h>
#include <esp_random.h>
#else
#include <random>
namespace {
uint32_t esp_random() { return std::random_device{}(); }
}  // namespace
#endif

namespace {
// The same hotspot name File Transfer's Create Hotspot uses, but never open: the
// password changes every time and only travels in the QR code and on the screen.
constexpr char HOTSPOT_SSID[] = "CrossPoint-Reader";
// The phone that is setting up, plus one spare for a phone that rejoins.
constexpr int HOTSPOT_MAX_CLIENTS = 2;
constexpr uint16_t DNS_PORT = 53;
constexpr uint16_t HTTP_PORT = 80;
// Long enough for a router that is slow to hand out an address.
constexpr unsigned long JOIN_TIMEOUT_MS = 20000;
// After joining, the hotspot stays up until the page has read the result, or this long.
constexpr unsigned long JOINED_LINGER_MS = 6000;
// Requests handled per loop pass, like File Transfer: a page load is a few of them.
constexpr int REQUESTS_PER_LOOP = 8;
}  // namespace

WifiPhoneSetupActivity::WifiPhoneSetupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("WifiPhoneSetup", renderer, mappedInput) {}

// Defined here, where DNSServer and WebServer are complete types.
WifiPhoneSetupActivity::~WifiPhoneSetupActivity() = default;

void WifiPhoneSetupActivity::onEnter() {
  Activity::onEnter();
  stage = Stage::Scanning;
  joinError = JoinError::None;
  succeeded = false;
  phoneSawJoined = false;
  joinSsid.clear();
  joinPassword.clear();
  joinedIp.clear();
  // Once per visit: 20 * 35 bytes, freed in onExit().
  networks.reserve(MAX_NETWORKS);
  requestUpdate();
  startScan();
}

void WifiPhoneSetupActivity::onExit() {
  Activity::onExit();
  stopHotspot();
  WiFi.scanDelete();
  if (succeeded) {
    // The caller gets the station connected, as WifiSelectionActivity hands it over:
    // dropping the hotspot switches AP+STA to STA and keeps the station's connection.
#ifndef SIMULATOR
    WiFi.softAPdisconnect(true);
#endif  // The simulator's stub has one status for both halves; its station is already alone.
  } else if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(false);
    delay(30);
    WiFi.mode(WIFI_OFF);
  }
  // Leave nothing of the password in memory once the screen is gone.
  joinPassword.assign(joinPassword.size(), '\0');
  joinPassword.clear();
  networks.clear();
  networks.shrink_to_fit();
  LOG_DBG("WPHONE", "Free heap at onExit end: %u", ESP.getFreeHeap());
}

void WifiPhoneSetupActivity::startScan() {
  // Low memory, CPU speed and the router name are handled the same way as a saved join.
  if (!SavedWifiConnect::startStation()) {
    LOG_ERR("WPHONE", "Cannot start the radio for the network scan");
    stage = Stage::StartFailed;
    requestUpdate();
    return;
  }
  WiFi.disconnect(false);
  delay(100);
  if (WiFi.scanNetworks(true) != WIFI_SCAN_RUNNING) {
    LOG_ERR("WPHONE", "Network scan did not start");
    finishScan(0);
  }
}

void WifiPhoneSetupActivity::finishScan(const int found) {
  networks.clear();
  int bestRssi = -1000;
  hotspotChannel = 1;
  for (int i = 0; i < found; i++) {
    const String ssid = WiFi.SSID(i);
    if (ssid.length() == 0 || ssid.length() > 32) continue;
    const int32_t rssi = WiFi.RSSI(i);
#ifndef SIMULATOR
    const int32_t channel = WiFi.channel(i);
#else
    const int32_t channel = 1;  // The simulator's scan has no channels.
#endif
    // The hotspot shares the radio with the network being joined, so it moves to that
    // network's channel when the join starts, and the phone can drop off for a moment.
    // Starting on the strongest network's channel (most likely the one being set up)
    // usually avoids that move.
    if (rssi > bestRssi && channel >= 1 && channel <= 13) {
      bestRssi = rssi;
      hotspotChannel = static_cast<uint8_t>(channel);
    }
    auto same = std::find_if(networks.begin(), networks.end(),
                             [&ssid](const Network& n) { return strcmp(n.ssid, ssid.c_str()) == 0; });
    if (same != networks.end()) {
      if (rssi > same->rssi) same->rssi = static_cast<int8_t>(rssi);
      continue;
    }
    if (networks.size() >= MAX_NETWORKS) {
      // Full: replace the weakest when this one is stronger.
      auto weakest = std::min_element(networks.begin(), networks.end(),
                                      [](const Network& a, const Network& b) { return a.rssi < b.rssi; });
      if (weakest->rssi >= rssi) continue;
      networks.erase(weakest);
    }
    Network network{};
    strlcpy(network.ssid, ssid.c_str(), sizeof(network.ssid));
    network.rssi = static_cast<int8_t>(std::max<int32_t>(rssi, -127));
    network.open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    networks.push_back(network);
  }
  WiFi.scanDelete();
  std::sort(networks.begin(), networks.end(), [](const Network& a, const Network& b) { return a.rssi > b.rssi; });
  LOG_INF("WPHONE", "Scan found %d, listing %u; hotspot on channel %u", found, static_cast<unsigned>(networks.size()),
          static_cast<unsigned>(hotspotChannel));

  if (!startHotspot()) {
    stage = Stage::StartFailed;
    requestUpdate();
    return;
  }
  stage = Stage::Waiting;
  requestUpdate();
}

bool WifiPhoneSetupActivity::startHotspot() {
  // Eight digits: easy to read off the screen if the camera won't scan.
  const uint32_t code = esp_random() % 100000000U;
  snprintf(hotspotPassword, sizeof(hotspotPassword), "%08lu", static_cast<unsigned long>(code));

  if (!WiFi.mode(WIFI_AP_STA)) {
    LOG_ERR("WPHONE", "Cannot switch to hotspot and station mode");
    return false;
  }
  delay(100);
  if (!WiFi.softAP(HOTSPOT_SSID, hotspotPassword, hotspotChannel, false, HOTSPOT_MAX_CLIENTS)) {
    LOG_ERR("WPHONE", "Hotspot did not start");
    return false;
  }
  delay(100);
  const IPAddress ip = WiFi.softAPIP();
  snprintf(hotspotIp, sizeof(hotspotIp), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
#ifndef SIMULATOR
  // A phone only runs its "does this network need a sign-in?" check, which opens the
  // setup page by itself, when it can look names up. Name the reader as the DNS server
  // in the DHCP answer, where the DNS server below answers every name with the reader.
  if (!WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0), IPAddress(static_cast<uint32_t>(0)), ip)) {
    LOG_ERR("WPHONE", "Could not offer the reader as DNS server; the page may not open by itself");
  }
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 4, 2)
  // Newer phones (Android 11+, iOS 14+) also read the sign-in page's address straight
  // from the DHCP answer (RFC 8910, option 114) and fetch it as JSON (RFC 8908; see "/").
  if (!WiFi.AP.enableDhcpCaptivePortal()) {
    LOG_ERR("WPHONE", "Could not announce the setup page over DHCP");
  }
#endif
#endif

  // Every name the phone looks up answers with the reader, so the phone's "sign in to
  // this network" check lands on the setup page and opens it by itself.
  dns = makeUniqueNoThrow<DNSServer>();
  server = makeUniqueNoThrow<WebServer>(HTTP_PORT);
  if (!dns || !server) {
    LOG_ERR("WPHONE", "OOM: setup page servers (free=%u maxAlloc=%u)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    stopHotspot();
    return false;
  }
  dns->setErrorReplyCode(DNSReplyCode::NoError);
  dns->start(DNS_PORT, "*", ip);
  static const char* collectedHeaders[] = {"Accept"};
  server->collectHeaders(collectedHeaders, 1);
  registerRoutes();
  server->begin();
  LOG_INF("WPHONE", "Setup hotspot up at %s (free=%u maxAlloc=%u)", hotspotIp, ESP.getFreeHeap(),
          ESP.getMaxAllocHeap());
  return true;
}

void WifiPhoneSetupActivity::stopHotspot() {
  if (server) {
    server->stop();
    server.reset();
  }
  if (dns) {
    dns->stop();
    dns.reset();
  }
}

void WifiPhoneSetupActivity::registerRoutes() {
  server->on("/", HTTP_GET, [this] {
    server->sendHeader("Cache-Control", "no-store");
    // The DHCP-announced address is fetched as the RFC 8908 captive portal API: say this
    // network is captive and where its sign-in page is, so the phone opens it.
    if (server->header("Accept").indexOf("application/captive+json") >= 0) {
      char json[96];
      snprintf(json, sizeof(json), "{\"captive\":true,\"user-portal-url\":\"http://%s/\"}", hotspotIp);
      server->send(200, "application/captive+json", json);
      return;
    }
    server->sendHeader("Content-Encoding", "gzip");
    server->send_P(200, "text/html", WifiSetupPageHtml, WifiSetupPageHtmlCompressedSize);
  });
  server->on("/networks", HTTP_GET, [this] { handleNetworks(); });
  server->on("/status", HTTP_GET, [this] { handleStatus(); });
  server->on("/join", HTTP_POST, [this] { handleJoin(); });
  // Phones check for a sign-in page by fetching a known address (Apple's
  // hotspot-detect.html, Android's generate_204, ...). Anything but the expected answer
  // opens the sign-in sheet; a redirect points it at the setup page.
  server->onNotFound([this] {
    if (server->method() != HTTP_GET && server->method() != HTTP_HEAD) {
      server->send(404, "text/plain", "Not found");
      return;
    }
    char location[32];
    snprintf(location, sizeof(location), "http://%s/", hotspotIp);
    server->sendHeader("Location", location, true);
    server->sendHeader("Cache-Control", "no-store");
    server->send(302, "text/plain", "");
  });
}

void WifiPhoneSetupActivity::handleNetworks() {
  JsonDocument doc;
  JsonArray list = doc.to<JsonArray>();
  for (const Network& network : networks) {
    JsonObject item = list.add<JsonObject>();
    item["s"] = network.ssid;
    item["r"] = network.rssi;
    item["o"] = network.open ? 1 : 0;
  }
  String body;
  serializeJson(doc, body);
  server->sendHeader("Cache-Control", "no-store");
  server->send(200, "application/json", body);
}

void WifiPhoneSetupActivity::handleStatus() {
  JsonDocument doc;
  const char* state = "waiting";
  if (stage == Stage::Joining) {
    state = "trying";
  } else if (stage == Stage::Joined) {
    state = "ok";
    phoneSawJoined = true;
  } else if (stage == Stage::JoinFailed) {
    state = "failed";
    doc["why"] = joinError == JoinError::NotFound ? "notfound" : "refused";
  }
  doc["s"] = state;
  doc["n"] = joinSsid;
  String body;
  serializeJson(doc, body);
  server->sendHeader("Cache-Control", "no-store");
  server->send(200, "application/json", body);
}

void WifiPhoneSetupActivity::handleJoin() {
  if (stage == Stage::Joining || stage == Stage::Joined) {
    server->send(409, "text/plain", "The reader is already joining a network.");
    return;
  }
  const String ssid = server->arg("ssid");
  const String password = server->arg("password");
  if (ssid.length() == 0 || ssid.length() > 32) {
    server->send(400, "text/plain", "Network names have 1 to 32 characters.");
    return;
  }
  // WPA passwords are 8 to 63 characters, or a 64-digit hex key; empty joins an open network.
  if (password.length() != 0 && (password.length() < 8 || password.length() > 64)) {
    server->send(400, "text/plain", "Wi-Fi passwords have 8 to 63 characters.");
    return;
  }

  {
    RenderLock lock(*this);
    joinSsid = ssid.c_str();
    joinPassword = password.c_str();
    joinError = JoinError::None;
    stage = Stage::Joining;
  }
  joinStartedAt = millis();
  LOG_INF("WPHONE", "Phone asked to join %s (password %s)", joinSsid.c_str(), joinPassword.empty() ? "none" : "given");

  // Only the station half: the hotspot and the phone on it stay up.
  WiFi.disconnect(false);
  delay(100);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  if (joinPassword.empty()) {
    WiFi.begin(joinSsid.c_str());
  } else {
    WiFi.begin(joinSsid.c_str(), joinPassword.c_str());
  }
  server->send(200, "text/plain", "Joining");
  requestUpdate();
}

void WifiPhoneSetupActivity::pollJoin() {
  if (stage != Stage::Joining) return;
  const wl_status_t status = WiFi.status();
  if (status == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    const IPAddress ip = WiFi.localIP();
    char ipText[16];
    snprintf(ipText, sizeof(ipText), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    LOG_INF("WPHONE", "Joined %s as %s after %lums", joinSsid.c_str(), ipText, millis() - joinStartedAt);
    {
      // Saving writes the SD card, which shares its bus with the display.
      RenderLock lock(*this);
      if (!WIFI_STORE.addCredential(joinSsid, joinPassword)) {
        LOG_ERR("WPHONE", "Could not save %s (8 networks saved already, or the card failed)", joinSsid.c_str());
      }
      WIFI_STORE.setLastConnectedSsid(joinSsid);
      joinedIp = ipText;
      stage = Stage::Joined;
    }
    // Remembers the channel and access point for Wi-Fi at Home's fast join.
    SavedWifiConnect::noteJoinResult(true);
    joinedAt = millis();
    requestUpdate();
    return;
  }
  const bool timedOut = millis() - joinStartedAt > JOIN_TIMEOUT_MS;
  // A status from the last try can linger for a moment after begin(); give it a second.
  const bool failed = millis() - joinStartedAt > 1000 && SavedWifiConnect::isJoinFailure(status);
  if (!failed && !timedOut) return;

  LOG_INF("WPHONE", "Could not join %s (status=%d, %lums)", joinSsid.c_str(), static_cast<int>(status),
          millis() - joinStartedAt);
  WiFi.disconnect(false);
  {
    RenderLock lock(*this);
    joinError = status == WL_NO_SSID_AVAIL ? JoinError::NotFound : JoinError::Refused;
    stage = Stage::JoinFailed;
  }
  requestUpdate();
}

void WifiPhoneSetupActivity::complete(const bool joined) {
  succeeded = joined;
  ActivityResult result;
  result.isCancelled = !joined;
  if (joined) result.data = WifiResult{true, joinSsid, joinedIp};
  setResult(std::move(result));
  finish();
}

void WifiPhoneSetupActivity::loop() {
  if (stage == Stage::Joined) {
    // Let the page read the result first, then hand the connection over.
    if (server) server->handleClient();
    if (phoneSawJoined || millis() - joinedAt > JOINED_LINGER_MS) complete(true);
    return;
  }

  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back) || mappedInput.wasHomeGesture() ||
      (stage == Stage::StartFailed && mappedInput.wasPressed(MappedInputManager::Button::Confirm))) {
    mappedInput.suppressNextBackRelease();
    complete(false);
    return;
  }

  if (stage == Stage::Scanning) {
    const int16_t found = WiFi.scanComplete();
    if (found == WIFI_SCAN_RUNNING) return;
    finishScan(found < 0 ? 0 : found);
    return;
  }

  if (!server) return;
  for (int i = 0; i < REQUESTS_PER_LOOP; i++) {
    dns->processNextRequest();
    server->handleClient();
  }
  pollJoin();
}

void WifiPhoneSetupActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (stage == Stage::Scanning) {
    renderMessage(tr(STR_WIFI_FROM_PHONE), tr(STR_SCANNING));
  } else if (stage == Stage::StartFailed) {
    renderMessage(tr(STR_CONNECTION_FAILED), tr(STR_ERROR_GENERAL_FAILURE));
  } else {
    renderSetup();
  }
  renderer.displayBuffer();
}

void WifiPhoneSetupActivity::renderMessage(const char* title, const char* detail) const {
  auto& theme = UITheme::getInstance();
  const auto& metrics = theme.getMetrics();
  const Rect safe = theme.getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_WIFI_FROM_PHONE), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_WIFI_FROM_PHONE), nullptr);
  }
  const Rect area{safe.x + metrics.contentSidePadding, safe.y, safe.width - metrics.contentSidePadding * 2,
                  safe.height};
  const int top = safe.y + safe.height / 2 - renderer.getLineHeight(UI_12_FONT_ID);
  const int titleHeight =
      UITheme::drawCenteredWrappedText(renderer, area, UI_12_FONT_ID, top, title, 2, true, EpdFontFamily::BOLD, 4);
  UITheme::drawCenteredWrappedText(renderer, area, UI_10_FONT_ID, top + titleHeight + 12, detail, 3, true,
                                   EpdFontFamily::REGULAR, 4);
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void WifiPhoneSetupActivity::renderSetup() const {
  auto& theme = UITheme::getInstance();
  const auto& metrics = theme.getMetrics();
  const Rect safe = theme.getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_WIFI_FROM_PHONE), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_WIFI_FROM_PHONE), nullptr);
  }

  const int pad = metrics.contentSidePadding;
  const int gap = metrics.verticalSpacing;
  const int top = TouchHeaderBackButton::contentTop(renderer, mappedInput) + gap;
  const int bottom = safe.y + safe.height - gap;
  const int line10 = renderer.getLineHeight(UI_10_FONT_ID);
  const int lineSmall = renderer.getLineHeight(SMALL_FONT_ID);

  // Portrait: steps above and below the code. Landscape: the code on the left.
  const bool landscape = safe.width > safe.height;
  const int qrSize = landscape ? std::min(bottom - top, safe.width / 2 - pad * 2)
                               : std::min(safe.width - pad * 2, (bottom - top) * 2 / 5);
  Rect text{safe.x + pad, top, safe.width - pad * 2, bottom - top};
  int y = top;
  int qrX = safe.x + (safe.width - qrSize) / 2;
  int qrY = top;
  if (landscape) {
    qrX = safe.x + pad;
    text = Rect{qrX + qrSize + pad * 2, top, safe.x + safe.width - pad - (qrX + qrSize + pad * 2), bottom - top};
  } else {
    y += UITheme::drawCenteredWrappedText(renderer, text, UI_10_FONT_ID, y, tr(STR_WIFI_FROM_PHONE_SCAN), 2, true,
                                          EpdFontFamily::BOLD, 2) +
         gap;
    qrY = y;
    y += qrSize + gap;
  }

  // Wi-Fi QR format (ZXing): the phone's camera offers to join. The password is digits
  // only, so nothing in it needs escaping.
  char wifiQr[80];
  snprintf(wifiQr, sizeof(wifiQr), "WIFI:T:WPA;S:%s;P:%s;;", HOTSPOT_SSID, hotspotPassword);
  QrUtils::drawQrCode(renderer, Rect{qrX, qrY, qrSize, qrSize}, wifiQr);

  if (landscape) {
    y += UITheme::drawCenteredWrappedText(renderer, text, UI_10_FONT_ID, y, tr(STR_WIFI_FROM_PHONE_SCAN), 2, true,
                                          EpdFontFamily::BOLD, 2) +
         gap;
  }

  char lineText[96];
  snprintf(lineText, sizeof(lineText), "%s%s", tr(STR_NETWORK_PREFIX), HOTSPOT_SSID);
  UITheme::drawCenteredText(renderer, text, UI_10_FONT_ID, y, lineText);
  y += line10;
  snprintf(lineText, sizeof(lineText), "%s: %s", tr(STR_PASSWORD), hotspotPassword);
  UITheme::drawCenteredText(renderer, text, UI_10_FONT_ID, y, lineText);
  y += line10 + gap * 2;

  y += UITheme::drawCenteredWrappedText(renderer, text, UI_10_FONT_ID, y, tr(STR_WIFI_FROM_PHONE_PAGE), 2, true,
                                        EpdFontFamily::BOLD, 2) +
       gap / 2;
  snprintf(lineText, sizeof(lineText), tr(STR_WIFI_FROM_PHONE_OPEN_FORMAT), hotspotIp);
  UITheme::drawCenteredText(renderer, text, SMALL_FONT_ID, y, lineText);
  y += lineSmall + gap;
  y += UITheme::drawCenteredWrappedText(renderer, text, SMALL_FONT_ID, y, tr(STR_WIFI_FROM_PHONE_TIP), 2, true,
                                        EpdFontFamily::REGULAR, 2) +
       gap * 2;

  // What the reader is doing now, in bold, under the steps.
  char status[160];
  switch (stage) {
    case Stage::Joining:
      snprintf(status, sizeof(status), tr(STR_WIFI_FROM_PHONE_JOINING_FORMAT), joinSsid.c_str());
      break;
    case Stage::JoinFailed:
      snprintf(status, sizeof(status),
               joinError == JoinError::NotFound ? tr(STR_WIFI_FROM_PHONE_NOT_FOUND_FORMAT)
                                                : tr(STR_WIFI_FROM_PHONE_REFUSED_FORMAT),
               joinSsid.c_str());
      break;
    case Stage::Joined:
      snprintf(status, sizeof(status), tr(STR_WIFI_FROM_PHONE_JOINED_FORMAT), joinSsid.c_str());
      break;
    case Stage::Scanning:
    case Stage::Waiting:
    case Stage::StartFailed:
      strlcpy(status, tr(STR_WIFI_FROM_PHONE_WAITING), sizeof(status));
      break;
  }
  UITheme::drawCenteredWrappedText(renderer, text, UI_12_FONT_ID, y, status, 3, true, EpdFontFamily::BOLD, 4);

  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_CANCEL)), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}
