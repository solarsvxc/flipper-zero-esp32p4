#include "app_wifi.h"
#include <WiFi.h>
#include "ping/ping_sock.h"
#include "lwip/ip_addr.h"

namespace {

WifiApInfo g_aps[WIFI_MAX_APS];
uint8_t    g_apCount   = 0;
bool       g_scanning  = false;

bool       g_connecting   = false;
uint32_t   g_connectStart = 0;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 10000;

LanHostInfo g_lanHosts[LAN_MAX_HOSTS];
uint8_t     g_lanHostCount = 0;
bool        g_lanActive    = false;
uint16_t    g_lanCurOctet  = 1;
uint8_t     g_lanBase[4]   = {0};
uint8_t     g_lanSelfOctet = 0;
uint8_t     g_lanGwOctet   = 0;

struct PingResultCtx {
  volatile bool     done;
  volatile bool     ok;
  volatile uint32_t rttMs;
};

void onPingSuccess(esp_ping_handle_t hdl, void* args) {
  auto* ctx = static_cast<PingResultCtx*>(args);
  uint32_t elapsed = 0;
  esp_ping_get_profile(hdl, ESP_PING_PROF_TIMEGAP, &elapsed, sizeof(elapsed));
  ctx->rttMs = elapsed;
  ctx->ok    = true;
}

void onPingTimeout(esp_ping_handle_t /*hdl*/, void* /*args*/) {
  // Handled via ctx->ok remaining false
}

void onPingEnd(esp_ping_handle_t /*hdl*/, void* args) {
  auto* ctx = static_cast<PingResultCtx*>(args);
  ctx->done = true;
}

bool pingHostOnce(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint16_t& rttOut) {
  PingResultCtx ctx{false, false, 0};

  esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
  cfg.count       = 1;
  cfg.interval_ms = 1;
  cfg.timeout_ms  = 40;
  cfg.data_size   = 16;
  IP_ADDR4(&cfg.target_addr, b0, b1, b2, b3);

  esp_ping_callbacks_t cbs{};
  cbs.cb_args         = &ctx;
  cbs.on_ping_success = onPingSuccess;
  cbs.on_ping_timeout = onPingTimeout;
  cbs.on_ping_end     = onPingEnd;

  esp_ping_handle_t hdl = nullptr;
  if (esp_ping_new_session(&cfg, &cbs, &hdl) != ESP_OK || hdl == nullptr) {
    return false;
  }

  esp_ping_start(hdl);
  uint32_t t0 = millis();
  while (!ctx.done && (millis() - t0) < 80) {
    delay(2);
  }
  esp_ping_stop(hdl);
  esp_ping_delete_session(hdl);

  rttOut = static_cast<uint16_t>(ctx.rttMs);
  return ctx.ok;
}

void addLanHost(uint8_t octet, uint16_t rttMs, bool isGw, bool isSelf) {
  if (g_lanHostCount >= LAN_MAX_HOSTS) return;
  LanHostInfo& h = g_lanHosts[g_lanHostCount++];
  h.ip[0]     = g_lanBase[0];
  h.ip[1]     = g_lanBase[1];
  h.ip[2]     = g_lanBase[2];
  h.ip[3]     = octet;
  h.rttMs     = rttMs;
  h.isGateway = isGw;
  h.isSelf    = isSelf;
}

}  // namespace

void wifiAppInit() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false);
}

void wifiStartScan() {
  WiFi.scanDelete();
  g_apCount  = 0;
  g_scanning = true;
  WiFi.scanNetworks(true, true);  // async=true, show_hidden=true
}

void wifiCancelScan() {
  if (g_scanning) {
    WiFi.scanDelete();
    g_scanning = false;
  }
}

bool wifiIsScanning() {
  return g_scanning;
}

bool wifiPollScan() {
  if (!g_scanning) return false;

  int16_t n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {
    return false;
  }

  g_scanning = false;
  if (n < 0) {
    g_apCount = 0;
    WiFi.scanDelete();
    return true;
  }

  g_apCount = (n > WIFI_MAX_APS) ? WIFI_MAX_APS : static_cast<uint8_t>(n);
  for (uint8_t i = 0; i < g_apCount; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) {
      snprintf(g_aps[i].ssid, sizeof(g_aps[i].ssid), "<hidden>");
    } else {
      snprintf(g_aps[i].ssid, sizeof(g_aps[i].ssid), "%s", s.c_str());
    }
    g_aps[i].rssi    = WiFi.RSSI(i);
    g_aps[i].channel = WiFi.channel(i);
    g_aps[i].encType = static_cast<uint8_t>(WiFi.encryptionType(i));
    const uint8_t* bssid = WiFi.BSSID(i);
    if (bssid) {
      memcpy(g_aps[i].bssid, bssid, 6);
    } else {
      memset(g_aps[i].bssid, 0, 6);
    }
  }
  WiFi.scanDelete();
  return true;
}

uint8_t wifiGetApCount() {
  return g_apCount;
}

const WifiApInfo* wifiGetAp(uint8_t idx) {
  if (idx >= g_apCount) return nullptr;
  return &g_aps[idx];
}

const char* wifiEncName(uint8_t encType) {
  switch (encType) {
    case WIFI_AUTH_OPEN:            return "OPEN";
    case WIFI_AUTH_WEP:             return "WEP";
    case WIFI_AUTH_WPA_PSK:         return "WPA";
    case WIFI_AUTH_WPA2_PSK:        return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "ENT";
    case WIFI_AUTH_WPA3_PSK:        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/3";
    default:                        return "SEC";
  }
}

void wifiStartConnect(uint8_t credIdx) {
  if (credIdx >= WIFI_CRED_COUNT) return;
  wifiCancelScan();
  WiFi.disconnect(false);
  delay(20);
  WiFi.begin(WIFI_CREDS[credIdx].ssid, WIFI_CREDS[credIdx].pass);
  g_connecting   = true;
  g_connectStart = millis();
}

void wifiDisconnect() {
  g_connecting = false;
  WiFi.disconnect(false);
}

bool wifiIsConnected() {
  return WiFi.status() == WL_CONNECTED;
}

int8_t wifiPollConnect() {
  if (WiFi.status() == WL_CONNECTED) {
    g_connecting = false;
    return 1;
  }
  if (!g_connecting || (millis() - g_connectStart) >= WIFI_CONNECT_TIMEOUT_MS) {
    g_connecting = false;
    return -1;
  }
  return 0;
}

void wifiGetIpSummary(char* ssidBuf, size_t ssidLen,
                      char* ipBuf, size_t ipLen,
                      char* gwBuf, size_t gwLen,
                      char* maskBuf, size_t maskLen,
                      char* dnsBuf, size_t dnsLen) {
  if (!wifiIsConnected()) {
    snprintf(ssidBuf, ssidLen, "Disconnected");
    snprintf(ipBuf,   ipLen,   "0.0.0.0");
    snprintf(gwBuf,   gwLen,   "0.0.0.0");
    snprintf(maskBuf, maskLen, "0.0.0.0");
    snprintf(dnsBuf,  dnsLen,  "0.0.0.0");
    return;
  }
  snprintf(ssidBuf, ssidLen, "%s", WiFi.SSID().c_str());
  snprintf(ipBuf,   ipLen,   "%s", WiFi.localIP().toString().c_str());
  snprintf(gwBuf,   gwLen,   "%s", WiFi.gatewayIP().toString().c_str());
  snprintf(maskBuf, maskLen, "%s", WiFi.subnetMask().toString().c_str());
  snprintf(dnsBuf,  dnsLen,  "%s", WiFi.dnsIP().toString().c_str());
}

bool lanScanStart() {
  if (!wifiIsConnected()) return false;

  IPAddress local = WiFi.localIP();
  IPAddress gw    = WiFi.gatewayIP();

  g_lanBase[0]   = local[0];
  g_lanBase[1]   = local[1];
  g_lanBase[2]   = local[2];
  g_lanBase[3]   = 0;
  g_lanSelfOctet = local[3];
  g_lanGwOctet   = (gw[0] == local[0] && gw[1] == local[1] && gw[2] == local[2]) ? gw[3] : 0;

  g_lanHostCount = 0;
  g_lanCurOctet  = 1;
  g_lanActive    = true;
  return true;
}

bool lanScanStep() {
  if (!g_lanActive || !wifiIsConnected()) {
    g_lanActive = false;
    return false;
  }

  if (g_lanCurOctet > 254) {
    g_lanActive = false;
    return false;
  }

  uint8_t host = static_cast<uint8_t>(g_lanCurOctet);
  if (host == g_lanSelfOctet) {
    addLanHost(host, 0, host == g_lanGwOctet, true);
  } else {
    uint16_t rtt = 0;
    if (pingHostOnce(g_lanBase[0], g_lanBase[1], g_lanBase[2], host, rtt)) {
      addLanHost(host, rtt, host == g_lanGwOctet, false);
    }
  }

  g_lanCurOctet++;
  if (g_lanCurOctet > 254) {
    g_lanActive = false;
    return false;
  }
  return true;
}

void lanScanStop() {
  g_lanActive = false;
}

uint8_t lanScanProgressPct() {
  if (g_lanCurOctet <= 1) return 0;
  if (g_lanCurOctet > 254) return 100;
  return static_cast<uint8_t>(((g_lanCurOctet - 1) * 100) / 254);
}

uint8_t lanScanCurrentOctet() {
  return (g_lanCurOctet > 254) ? 254 : static_cast<uint8_t>(g_lanCurOctet);
}

uint8_t lanGetHostCount() {
  return g_lanHostCount;
}

const LanHostInfo* lanGetHost(uint8_t idx) {
  if (idx >= g_lanHostCount) return nullptr;
  return &g_lanHosts[idx];
}
