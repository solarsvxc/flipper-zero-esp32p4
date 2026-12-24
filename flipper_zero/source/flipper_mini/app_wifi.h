#pragma once
#include <Arduino.h>
#include "config.h"

constexpr uint8_t WIFI_MAX_APS   = 24;
constexpr uint8_t LAN_MAX_HOSTS  = 48;

/** Stores metadata for one scanned WiFi access point. */
struct WifiApInfo {
  char    ssid[33];
  int32_t rssi;
  int32_t channel;
  uint8_t encType;
  uint8_t bssid[6];
};

/** Stores one discovered online host on the local /24 LAN. */
struct LanHostInfo {
  uint8_t  ip[4];
  uint16_t rttMs;
  bool     isGateway;
  bool     isSelf;
};

/** Initializes WiFi in STA mode (disconnected until requested). */
void wifiAppInit();

/** Async nearby WiFi scanning API. */
void              wifiStartScan();
void              wifiCancelScan();
bool              wifiIsScanning();
/** Returns true when scan finished (results ready). */
bool              wifiPollScan();
uint8_t           wifiGetApCount();
const WifiApInfo* wifiGetAp(uint8_t idx);
const char*       wifiEncName(uint8_t encType);

/** Saved credential connection API. */
void    wifiStartConnect(uint8_t credIdx);
void    wifiDisconnect();
bool    wifiIsConnected();
/** Returns: 0 = connecting, 1 = connected, -1 = failed/timeout. */
int8_t  wifiPollConnect();

/** Active IP info helpers. */
void wifiGetIpSummary(char* ssidBuf, size_t ssidLen,
                      char* ipBuf, size_t ipLen,
                      char* gwBuf, size_t gwLen,
                      char* maskBuf, size_t maskLen,
                      char* dnsBuf, size_t dnsLen);

/** Non-blocking /24 LAN ICMP ping scanner API. */
bool               lanScanStart();
/** Scans one host per call; returns true while still in progress, false when done. */
bool               lanScanStep();
void               lanScanStop();
uint8_t            lanScanProgressPct();
uint8_t            lanScanCurrentOctet();
uint8_t            lanGetHostCount();
const LanHostInfo* lanGetHost(uint8_t idx);
