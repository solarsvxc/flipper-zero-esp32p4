// ESP32-WROOM DevKit + one nRF24L01. Arduino ESP32 core 3.3.11.
#include <Arduino.h>
#include <SPI.h>
#include <RF24.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <esp_random.h>
#include <time.h>
#include <assert.h>

#if !CONFIG_IDF_TARGET_ESP32
#error "This pin map is for classic ESP32 DevKit (WROOM), not S3/P4/C3."
#endif

constexpr uint8_t NRF_CE_PIN = 22;
constexpr uint8_t NRF_CSN_PIN = 27;
RF24 radio(NRF_CE_PIN, NRF_CSN_PIN);
bool radioReady = false;

constexpr uint32_t DOWNLOAD_BYTES = 4000000;
constexpr uint32_t UPLOAD_BYTES = 1000000;
constexpr uint32_t TRANSFER_LIMIT_MS = 45000;
constexpr int LATENCY_SAMPLES = 5;
char transferBuffer[4096];

double mbps(uint32_t bytes, uint32_t elapsedMs) {
  return elapsedMs ? (double(bytes) * 8.0 / (elapsedMs * 1000.0)) : 0.0;
}

const char *authName(wifi_auth_mode_t auth) {
  switch (auth) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA-PSK";
    case WIFI_AUTH_WPA2_PSK: return "WPA2-PSK";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2-PSK";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-Enterprise";
    case WIFI_AUTH_WPA3_PSK: return "WPA3-SAE";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    case WIFI_AUTH_OWE: return "OWE";
    default: return "Other (see numeric ID)";
  }
}

const char *cipherName(wifi_cipher_type_t cipher) {
  switch (cipher) {
    case WIFI_CIPHER_TYPE_NONE: return "NONE";
    case WIFI_CIPHER_TYPE_WEP40: return "WEP40";
    case WIFI_CIPHER_TYPE_WEP104: return "WEP104";
    case WIFI_CIPHER_TYPE_TKIP: return "TKIP";
    case WIFI_CIPHER_TYPE_CCMP: return "CCMP/AES";
    case WIFI_CIPHER_TYPE_TKIP_CCMP: return "TKIP+CCMP";
    case WIFI_CIPHER_TYPE_AES_CMAC128: return "AES-CMAC128";
    default: return "Other (see numeric ID)";
  }
}

// No echo; preserve spaces in SSIDs/passwords and reject truncated input.
bool readLine(char *out, size_t capacity) {
  size_t used = 0;
  bool overflow = false;
  uint32_t start = millis();
  out[0] = 0;
  while (millis() - start < 90000) {
    if (!Serial.available()) { delay(5); continue; }
    int ch = Serial.read();
    if (ch == '\r') continue;
    if (ch == '\n') {
      out[used] = 0;
      if (overflow) Serial.println("Input too long; cancelled.");
      return !overflow;
    }
    if (ch == '\b' || ch == 127) {
      if (used) --used;
    } else if (ch > 0 && used + 1 < capacity) {
      out[used++] = char(ch);
    } else {
      overflow = true;
    }
  }
  out[0] = 0;
  Serial.println("Input timeout; cancelled.");
  return false;
}

void scanNetworks() {
  Serial.println("Scanning 2.4 GHz (hidden SSIDs included)...");
  int n = WiFi.scanNetworks(false, true);
  if (n < 0) {
    Serial.printf("Scan failed: %d\n", n);
    WiFi.scanDelete();
    return;
  }
  Serial.println("No | SSID | BSSID | RSSI dBm | Channel | Security (ID)");
  for (int i = 0; i < n; ++i) {
    String ssid = WiFi.SSID(i);
    Serial.printf("%2d | %s | %s | %ld | %ld | %s (%d)\n", i + 1,
                  ssid.length() ? ssid.c_str() : "<hidden>",
                  WiFi.BSSIDstr(i).c_str(), long(WiFi.RSSI(i)),
                  long(WiFi.channel(i)), authName(WiFi.encryptionType(i)),
                  int(WiFi.encryptionType(i)));
  }
  WiFi.scanDelete();
}

void showInfo() {
  wifi_ap_record_t ap = {};
  if (WiFi.status() != WL_CONNECTED || esp_wifi_sta_get_ap_info(&ap) != ESP_OK) {
    Serial.println("Not connected.");
    return;
  }
  int frequency = ap.primary == 14 ? 2484 : 2407 + 5 * ap.primary;
  Serial.println("\n--- Connected WiFi ---");
  Serial.printf("SSID: %s\nBSSID: %s\nSTA MAC: %s\n",
                WiFi.SSID().c_str(), WiFi.BSSIDstr().c_str(), WiFi.macAddress().c_str());
  Serial.printf("Band: 2.4 GHz\nPrimary channel: %u (%d MHz)\nRSSI: %d dBm\n",
                ap.primary, frequency, ap.rssi);
  Serial.printf("AP secondary channel: %s\n",
                ap.second == WIFI_SECOND_CHAN_ABOVE ? "above (+4)" :
                ap.second == WIFI_SECOND_CHAN_BELOW ? "below (-4)" : "none");
  Serial.printf("AP advertised channel width: %d MHz\n",
                ap.second == WIFI_SECOND_CHAN_NONE ? 20 : 40);
  wifi_bandwidth_t bw;
  if (esp_wifi_get_bandwidth(WIFI_IF_STA, &bw) == ESP_OK)
    Serial.printf("STA configured bandwidth: %d MHz (not measured throughput)\n",
                  bw == WIFI_BW_HT40 ? 40 : 20);
  Serial.printf("AP PHY flags: 11b=%u 11g=%u 11n=%u LR=%u\n",
                unsigned(ap.phy_11b), unsigned(ap.phy_11g),
                unsigned(ap.phy_11n), unsigned(ap.phy_lr));
  Serial.printf("Security: %s (%d)\nPairwise cipher: %s (%d)\nGroup cipher: %s (%d)\n",
                authName(ap.authmode), int(ap.authmode), cipherName(ap.pairwise_cipher),
                int(ap.pairwise_cipher), cipherName(ap.group_cipher), int(ap.group_cipher));
  Serial.printf("WPS advertised: %s\nCountry: %.3s; channels %u..%u\n",
                ap.wps ? "yes" : "no", ap.country.cc, ap.country.schan,
                unsigned(ap.country.schan + ap.country.nchan - (ap.country.nchan ? 1 : 0)));
  Serial.printf("IPv4: %s\nSubnet: %s\nGateway: %s\nDNS1: %s\nDNS2: %s\n",
                WiFi.localIP().toString().c_str(), WiFi.subnetMask().toString().c_str(),
                WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP(0).toString().c_str(),
                WiFi.dnsIP(1).toString().c_str());
  Serial.println("Unavailable: ISP plan, router model, client list, negotiated PHY rate, SNR/noise.");
}

void connectNetwork() {
  char ssid[33] = {};
  char password[65] = {};
  Serial.println("Enter exact SSID (also works with hidden networks):");
  if (!readLine(ssid, sizeof(ssid)) || !ssid[0]) return;
  Serial.println("Enter password, or an empty line for an open network (no echo):");
  if (!readLine(password, sizeof(password))) {
    memset(password, 0, sizeof(password));
    return;
  }
  WiFi.disconnect(false, false);
  WiFi.setAutoReconnect(false);
  WiFi.begin(ssid, password[0] ? password : nullptr);
  memset(password, 0, sizeof(password));
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) delay(100);
  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("Connect failed (status %d). Check SSID/password/security.\n", int(WiFi.status()));
    WiFi.disconnect(false, false);
    return;
  }
  WiFi.setAutoReconnect(true);
  configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
  showInfo();
}

// One bounded HTTPS request. The upload uses generated bytes, never user data.
// shortcut: one connection and fixed payloads; use a PC test for line-rate benchmarking.
bool measureTransfer(bool upload, uint32_t bytes, double &rate, uint32_t &elapsed) {
  String url = upload ? "https://speed.cloudflare.com/__up" :
                       "https://speed.cloudflare.com/__down?bytes=" + String(bytes);
  esp_http_client_config_t config = {};
  config.url = url.c_str();
  config.method = upload ? HTTP_METHOD_POST : HTTP_METHOD_GET;
  config.timeout_ms = 5000;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.buffer_size = sizeof(transferBuffer);
  config.disable_auto_redirect = true;
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) { Serial.println("HTTP allocation failed."); return false; }
  esp_http_client_set_header(client, "Accept-Encoding", "identity");
  esp_http_client_set_header(client, "Cache-Control", "no-cache");
  esp_http_client_set_header(client, "Content-Type", "application/octet-stream");
  if (upload) esp_fill_random(transferBuffer, sizeof(transferBuffer));
  uint32_t deadlineStart = millis();
  bool ok = esp_http_client_open(client, upload ? bytes : 0) == ESP_OK;
  // Open includes DNS/TCP/TLS and request headers; measure from this point onward.
  uint32_t start = millis();
  uint32_t sent = 0;
  while (ok && upload && sent < bytes) {
    if (millis() - deadlineStart >= TRANSFER_LIMIT_MS || WiFi.status() != WL_CONNECTED) {
      ok = false;
      break;
    }
    int count = esp_http_client_write(client, transferBuffer,
                                     min(uint32_t(sizeof(transferBuffer)), bytes - sent));
    if (count <= 0) { ok = false; break; }
    sent += count;
    delay(1);
  }
  int status = 0;
  if (ok) {
    int64_t length = esp_http_client_fetch_headers(client);
    status = esp_http_client_get_status_code(client);
    ok = length >= 0 && status == 200;
  }
  uint32_t received = 0;
  while (ok && !esp_http_client_is_complete_data_received(client)) {
    if (millis() - deadlineStart >= TRANSFER_LIMIT_MS || WiFi.status() != WL_CONNECTED) {
      ok = false;
      break;
    }
    int count = esp_http_client_read(client, transferBuffer, sizeof(transferBuffer));
    if (count < 0) { ok = false; break; }
    if (count == 0) {
      ok = esp_http_client_is_complete_data_received(client);
      break;
    }
    received += count;
    if (received > (upload ? 8192u : bytes)) { ok = false; break; }
    delay(1);
  }
  elapsed = millis() - start;
  ok = ok && millis() - deadlineStart < TRANSFER_LIMIT_MS &&
       (upload ? sent == bytes : received == bytes);
  if (ok) rate = mbps(bytes, elapsed);
  else Serial.printf("Test failed: HTTP=%d sent=%lu received=%lu; no speed result.\n",
                     status, (unsigned long)sent, (unsigned long)received);
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  return ok;
}

void speedTest() {
  if (WiFi.status() != WL_CONNECTED) { Serial.println("Connect WiFi first (c)."); return; }
  Serial.println("Speed test: Cloudflare HTTPS; ~4 MB download + 1 MB upload + overhead.");
  Serial.println("Waiting up to 15 s for NTP clock (required for TLS verification)...");
  uint32_t start = millis();
  while (time(nullptr) < 1767225600 && millis() - start < 15000) delay(100);
  if (time(nullptr) < 1767225600) {
    Serial.println("Clock not synchronized. Check Internet/NTP; retry t. TLS stays verified.");
    return;
  }
  wifi_ps_type_t previousSleep;
  if (esp_wifi_get_ps(&previousSleep) != ESP_OK || esp_wifi_set_ps(WIFI_PS_NONE) != ESP_OK) {
    Serial.println("Cannot configure WiFi power save for measurement.");
    return;
  }
  Serial.println("Measuring HTTP latency...");
  double latency = 0, jitter = 0, unusedRate = 0;
  uint32_t previous = 0;
  int successes = 0, pairs = 0;
  bool previousValid = false;
  for (int i = 0; i < LATENCY_SAMPLES; ++i) {
    uint32_t duration = 0;
    if (measureTransfer(false, 0, unusedRate, duration)) {
      Serial.printf("HTTP latency %d: %lu ms\n", i + 1, (unsigned long)duration);
      latency += duration;
      if (previousValid) { jitter += fabs(double(duration) - previous); ++pairs; }
      previous = duration;
      previousValid = true;
      ++successes;
    } else previousValid = false;
    delay(150);
  }
  Serial.println("Downloading 4 MB...");
  double down = 0, up = 0;
  uint32_t downTime = 0, upTime = 0;
  bool downOk = measureTransfer(false, DOWNLOAD_BYTES, down, downTime);
  Serial.println("Uploading 1 MB...");
  bool upOk = measureTransfer(true, UPLOAD_BYTES, up, upTime);
  if (esp_wifi_set_ps(previousSleep) != ESP_OK) Serial.println("Warning: power save restore failed.");
  Serial.println("\n--- Speedtest result (single HTTPS connection, not Ookla) ---");
  Serial.printf("HTTP probes successful: %d/%d (not ICMP packet loss)\n", successes, LATENCY_SAMPLES);
  if (successes) Serial.printf("HTTP latency mean: %.1f ms (excludes DNS/TCP/TLS setup)\n", latency / successes);
  if (pairs) Serial.printf("HTTP jitter, mean adjacent difference: %.1f ms\n", jitter / pairs);
  if (downOk) Serial.printf("Download: %.2f Mbps; %lu bytes in %lu ms\n", down, (unsigned long)DOWNLOAD_BYTES, (unsigned long)downTime);
  else Serial.println("Download: FAILED");
  if (upOk) Serial.printf("Upload: %.2f Mbps; %lu bytes in %lu ms (includes response)\n", up, (unsigned long)UPLOAD_BYTES, (unsigned long)upTime);
  else Serial.println("Upload: FAILED");
  Serial.println("ESP32 CPU/TLS, signal and test server limit results; this is not ISP line capacity.");
}

void showRadio() {
  if (!radioReady || !radio.isChipConnected()) {
    Serial.println("NRF24L01: NOT DETECTED. Check 3.3 V, GND, SPI, CE and CSN wiring.");
    return;
  }
  Serial.println("NRF24L01: detected; CE=22, CSN=27, SCK=18, MISO=19, MOSI=23.");
  Serial.println("Configured: channel 100 (2500 MHz), 1 Mbps, PA_LOW; currently powered down.");
  Serial.println("The NRF24 does not scan/connect to Wi-Fi; ESP32 built-in Wi-Fi handles that.");
}

void help() {
  Serial.println("\ns=scan | c=connect | i=info | t=speedtest | n=NRF24 status | d=disconnect | h=help");
  Serial.println("Serial: 115200 baud, Newline or Both NL & CR. Credentials are not echoed/saved to NVS.");
}

void setup() {
  Serial.begin(115200);
  SPI.begin(18, 19, 23);
  radioReady = radio.begin(&SPI);
  if (radioReady) {
    radio.setChannel(100);
    radio.setDataRate(RF24_1MBPS);
    radio.setPALevel(RF24_PA_LOW);
    radio.powerDown();
  }
  assert(mbps(1000000, 1000) == 8.0);
  assert(mbps(1000000, 0) == 0.0);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  delay(500);
  showRadio();
  help();
  scanNetworks();
}

void loop() {
  if (Serial.available()) {
    char command[8];
    if (readLine(command, sizeof(command))) {
      if (strlen(command) != 1) { help(); return; }
      switch (command[0]) {
        case 's': scanNetworks(); break;
        case 'c': connectNetwork(); break;
        case 'i': showInfo(); break;
        case 't': speedTest(); break;
        case 'n': showRadio(); break;
        case 'd':
          WiFi.setAutoReconnect(false);
          WiFi.disconnect(false, false);
          Serial.println("Disconnected.");
          break;
        default: help(); break;
      }
    }
  }
  delay(10);
}
