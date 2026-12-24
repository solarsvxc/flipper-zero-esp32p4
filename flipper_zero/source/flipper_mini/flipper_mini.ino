#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "input_encoder.h"
#include "ui_oled.h"
#include "app_ir.h"
#include "app_wifi.h"
#include "app_subghz.h"

namespace {

enum AppState {
  STATE_HOME = 0,
  STATE_IR_MENU,
  STATE_IR_CAPTURE,
  STATE_IR_SLOTS,
  STATE_WIFI_MENU,
  STATE_WIFI_SCAN,
  STATE_WIFI_DETAIL,
  STATE_WIFI_SAVED,
  STATE_WIFI_CONNECTING,
  STATE_WIFI_IP,
  STATE_WIFI_LAN_SCAN,
  STATE_RF_MENU,
  STATE_RF_CAPTURE,
  STATE_RF_SLOTS,
  STATE_RF_FREQ,
  STATE_SYS_INFO
};

AppState g_state      = STATE_HOME;
uint8_t  g_menuIdx    = 0;
uint8_t  g_detailIdx  = 0;
uint8_t  g_connectIdx = 0;
uint32_t g_connectMs  = 0;
bool     g_dirty      = true;

IrSlot   g_lastIr{};
bool     g_hasLastIr  = false;
RfSlot   g_lastRf{};
bool     g_hasLastRf  = false;
bool     g_lanRunning = false;

constexpr uint8_t RF_GRAPH_W     = 120;
int8_t   g_rfRssiHist[RF_GRAPH_W];
float    g_rfLastRssi            = -110.0f;
uint32_t g_rfLastSampleMs        = 0;
bool     g_lastIrRxActive        = false;
uint32_t g_irLastPollUiMs        = 0;

void resetRfGraph() {
  for (uint8_t i = 0; i < RF_GRAPH_W; i++) {
    g_rfRssiHist[i] = -110;
  }
  g_rfLastRssi     = -110.0f;
  g_rfLastSampleMs = 0;
}

void setState(AppState next, uint8_t idx = 0) {
  g_state   = next;
  g_menuIdx = idx;
  g_dirty   = true;
}

uint8_t wrapIndex(int32_t cur, int8_t delta, uint8_t count) {
  if (count == 0) return 0;
  int32_t next = (cur + delta) % static_cast<int32_t>(count);
  if (next < 0) next += count;
  return static_cast<uint8_t>(next);
}

// --- Screen Renderers ---

void renderHome() {
  static const char* const HOME_ITEMS[] = {
    "1. IR Remote",
    "2. WiFi & IP",
    "3. Sub-GHz 433",
    "4. System Info"
  };
  uiDrawMenu("FLIPPER MINI", HOME_ITEMS, 4, g_menuIdx,
             wifiIsConnected() ? "WiFi" : nullptr);
}

void renderIrMenu() {
  char slotsLabel[24];
  snprintf(slotsLabel, sizeof(slotsLabel), "Saved Slots (%u)", irGetSlotCount());
  const char* items[] = {
    "Capture (IR-Rec)",
    slotsLabel,
    "< Back"
  };
  uiDrawMenu("IR REMOTE", items, 3, g_menuIdx);
}

void renderIrCapture() {
  bool rxNow = irIsReceiving();
  uiDrawHeader("IR CAPTURE", rxNow ? "RX*" : "38kHz");

  u8g2.setFont(u8g2_font_5x7_tf);
  if (g_hasLastIr) {
    char info[28];
    if (g_lastIr.isNec) {
      snprintf(info, sizeof(info), "NEC A:%02X C:%02X (%up)",
               g_lastIr.addr, g_lastIr.cmd, g_lastIr.count);
    } else {
      snprintf(info, sizeof(info), "RAW Frame (%u pulses)", g_lastIr.count);
    }
    u8g2.drawStr(2, 14, info);
  } else {
    u8g2.drawStr(2, 14, "Aim remote & press...");
  }
  u8g2.setFont(u8g2_font_6x10_tf);

  u8g2.drawFrame(2, 23, 124, 29);
  constexpr uint8_t WAVE_X0 = 4;
  constexpr uint8_t WAVE_W  = 120;
  constexpr uint8_t Y_HIGH  = 27;
  constexpr uint8_t Y_LOW   = 47;

  if (g_hasLastIr && g_lastIr.count > 0) {
    uint32_t totalUs = 0;
    for (uint16_t i = 0; i < g_lastIr.count; i++) {
      totalUs += (g_lastIr.pulses[i] & 0x7FFF);
    }
    if (totalUs > 0) {
      uint32_t accUs = 0;
      uint8_t  prevX = WAVE_X0;
      uint8_t  prevY = Y_LOW;
      for (uint16_t i = 0; i < g_lastIr.count; i++) {
        bool     isMark = (g_lastIr.pulses[i] & 0x8000) != 0;
        uint16_t us     = g_lastIr.pulses[i] & 0x7FFF;
        accUs += us;
        uint8_t nextX = WAVE_X0 + static_cast<uint8_t>((accUs * WAVE_W) / totalUs);
        if (nextX > WAVE_X0 + WAVE_W) nextX = WAVE_X0 + WAVE_W;
        uint8_t curY = isMark ? Y_HIGH : Y_LOW;

        if (i > 0 && curY != prevY) {
          u8g2.drawVLine(prevX, Y_HIGH, Y_LOW - Y_HIGH + 1);
        }
        if (nextX > prevX) {
          u8g2.drawHLine(prevX, curY, nextX - prevX);
        } else {
          u8g2.drawPixel(prevX, curY);
        }
        prevX = nextX;
        prevY = curY;
      }
    }
  } else {
    u8g2.drawHLine(WAVE_X0, Y_LOW, WAVE_W);
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(24, 31, "Waiting 38kHz...");
    u8g2.setFont(u8g2_font_6x10_tf);
  }

  uiDrawFooter(g_hasLastIr ? "[Click] Save  [Hold] Back" : "[Hold] Back");
  u8g2.sendBuffer();
}

void renderIrSlots() {
  uint8_t n = irGetSlotCount();
  const char* items[IR_MAX_SLOTS + 1];
  for (uint8_t i = 0; i < n; i++) {
    items[i] = irGetSlot(i)->label;
  }
  items[n] = "< Back";
  uiDrawMenu("IR SLOTS (RAM)", items, n + 1, g_menuIdx, "TX");
}

void renderWifiMenu() {
  static const char* const WIFI_ITEMS[] = {
    "Scan Nearby",
    "Saved WiFi",
    "IP & LAN Scan",
    "< Back"
  };
  uiDrawMenu("WIFI & IP", WIFI_ITEMS, 4, g_menuIdx,
             wifiIsConnected() ? "ON" : "OFF");
}

void renderWifiScan() {
  if (wifiIsScanning()) {
    uiDrawHeader("WIFI SCAN", "...");
    u8g2.drawStr(16, 28, "Scanning 2.4GHz...");
    uiDrawFooter("[Hold] Cancel");
    u8g2.sendBuffer();
    return;
  }

  uint8_t n = wifiGetApCount();
  static char rowBuf[WIFI_MAX_APS][24];
  const char* items[WIFI_MAX_APS + 2];

  for (uint8_t i = 0; i < n; i++) {
    const WifiApInfo* ap = wifiGetAp(i);
    char lock = (ap->encType == WIFI_AUTH_OPEN) ? ' ' : '*';
    snprintf(rowBuf[i], sizeof(rowBuf[i]), "%-12.12s %3ld%c",
             ap->ssid, static_cast<long>(ap->rssi), lock);
    items[i] = rowBuf[i];
  }
  items[n]     = "[Rescan]";
  items[n + 1] = "< Back";

  char badge[8];
  snprintf(badge, sizeof(badge), "%uAP", n);
  uiDrawMenu("NEARBY WIFI", items, n + 2, g_menuIdx, badge);
}

void renderWifiDetail() {
  const WifiApInfo* ap = wifiGetAp(g_detailIdx);
  if (!ap) {
    setState(STATE_WIFI_SCAN, 0);
    return;
  }

  uiDrawHeader("AP DETAIL", wifiEncName(ap->encType));
  char l1[26], l2[26], l3[26];
  snprintf(l1, sizeof(l1), "SSID: %.17s", ap->ssid);
  snprintf(l2, sizeof(l2), "RSSI:%ld dBm  Ch:%ld",
           static_cast<long>(ap->rssi), static_cast<long>(ap->channel));
  snprintf(l3, sizeof(l3), "%02X:%02X:%02X:%02X:%02X:%02X",
           ap->bssid[0], ap->bssid[1], ap->bssid[2],
           ap->bssid[3], ap->bssid[4], ap->bssid[5]);

  u8g2.drawStr(2, 15, l1);
  u8g2.drawStr(2, 27, l2);
  u8g2.drawStr(2, 39, l3);
  uiDrawFooter("[Click/Hold] Back");
  u8g2.sendBuffer();
}

void renderWifiSaved() {
  const char* items[WIFI_CRED_COUNT + 1];
  for (uint8_t i = 0; i < WIFI_CRED_COUNT; i++) {
    items[i] = WIFI_CREDS[i].ssid;
  }
  items[WIFI_CRED_COUNT] = "< Back";
  uiDrawMenu("SAVED WIFI", items, WIFI_CRED_COUNT + 1, g_menuIdx);
}

void renderWifiConnecting() {
  uiDrawHeader("CONNECTING");
  char line1[26], line2[26];
  snprintf(line1, sizeof(line1), "SSID: %.16s", WIFI_CREDS[g_connectIdx].ssid);
  uint32_t sec = (millis() - g_connectMs) / 1000;
  snprintf(line2, sizeof(line2), "Wait... %lus", static_cast<unsigned long>(sec));
  u8g2.drawStr(2, 20, line1);
  u8g2.drawStr(2, 34, line2);
  uiDrawFooter("[Hold] Cancel");
  u8g2.sendBuffer();
}

void renderWifiIp() {
  uiDrawHeader("IP INFO", wifiIsConnected() ? "UP" : "DOWN");

  if (!wifiIsConnected()) {
    u8g2.drawStr(2, 20, "Not connected.");
    u8g2.drawStr(2, 33, "Use Saved WiFi first");
    uiDrawFooter("[Hold] Back");
    u8g2.sendBuffer();
    return;
  }

  char ssid[24], ip[20], gw[20], mask[20], dns[20];
  wifiGetIpSummary(ssid, sizeof(ssid), ip, sizeof(ip),
                   gw, sizeof(gw), mask, sizeof(mask), dns, sizeof(dns));

  char l1[26], l2[26], l3[26], l4[26];
  snprintf(l1, sizeof(l1), "IP:  %s", ip);
  snprintf(l2, sizeof(l2), "GW:  %s", gw);
  snprintf(l3, sizeof(l3), "MSK: %s", mask);
  snprintf(l4, sizeof(l4), "DNS: %s", dns);
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(2, 14, l1);
  u8g2.drawStr(2, 23, l2);
  u8g2.drawStr(2, 32, l3);
  u8g2.drawStr(2, 41, l4);
  u8g2.setFont(u8g2_font_6x10_tf);

  uiDrawFooter("[Click] Scan /24 [Hold]Back");
  u8g2.sendBuffer();
}

void renderWifiLanScan() {
  if (g_lanRunning) {
    uint8_t pct = lanScanProgressPct();
    char badge[8];
    snprintf(badge, sizeof(badge), "%u%%", pct);
    uiDrawHeader("LAN SCAN /24", badge);

    char l1[26], l2[26];
    snprintf(l1, sizeof(l1), "Host .%u / 254", lanScanCurrentOctet());
    snprintf(l2, sizeof(l2), "Online found: %u", lanGetHostCount());
    u8g2.drawStr(2, 16, l1);
    u8g2.drawStr(2, 28, l2);

    u8g2.drawFrame(4, 41, 120, 8);
    uint8_t barW = (116 * pct) / 100;
    if (barW > 0) u8g2.drawBox(6, 43, barW, 4);

    uiDrawFooter("[Hold] Stop & View");
    u8g2.sendBuffer();
    return;
  }

  uint8_t n = lanGetHostCount();
  static char rowBuf[LAN_MAX_HOSTS][24];
  const char* items[LAN_MAX_HOSTS + 2];

  for (uint8_t i = 0; i < n; i++) {
    const LanHostInfo* h = lanGetHost(i);
    const char* tag = h->isSelf ? "ME" : (h->isGateway ? "GW" : "");
    if (tag[0] != '\0') {
      snprintf(rowBuf[i], sizeof(rowBuf[i]), "%u.%u.%u.%u [%s]",
               h->ip[0], h->ip[1], h->ip[2], h->ip[3], tag);
    } else {
      snprintf(rowBuf[i], sizeof(rowBuf[i]), "%u.%u.%u.%u %ums",
               h->ip[0], h->ip[1], h->ip[2], h->ip[3], h->rttMs);
    }
    items[i] = rowBuf[i];
  }
  items[n]     = "[Rescan /24]";
  items[n + 1] = "< Back";

  char badge[8];
  snprintf(badge, sizeof(badge), "%u", n);
  uiDrawMenu("ONLINE HOSTS", items, n + 2, g_menuIdx, badge);
}

void renderRfMenu() {
  char slotsLabel[24];
  char freqLabel[24];
  snprintf(slotsLabel, sizeof(slotsLabel), "Saved Slots (%u)", rfGetSlotCount());
  snprintf(freqLabel, sizeof(freqLabel), "Freq: %.2f MHz", rfGetFreqHz() / 1e6f);

  const char* items[] = {
    "Capture OOK 433",
    slotsLabel,
    freqLabel,
    "< Back"
  };
  uiDrawMenu("SUB-GHZ 433", items, 4, g_menuIdx,
             rfIsPresent() ? "CC11" : "ERR");
}

void renderRfCapture() {
  char badge[12];
  if (rfIsPresent()) {
    snprintf(badge, sizeof(badge), "%ddBm", static_cast<int>(g_rfLastRssi));
  } else {
    snprintf(badge, sizeof(badge), "ERR");
  }
  uiDrawHeader("433 LIVE", badge);

  if (!rfIsPresent()) {
    u8g2.drawStr(2, 22, "CC1101 not found!");
    u8g2.drawStr(2, 34, "Check SPI / CSN13");
    uiDrawFooter("[Hold] Back");
    u8g2.sendBuffer();
    return;
  }

  u8g2.setFont(u8g2_font_5x7_tf);
  char info[28];
  if (g_hasLastRf) {
    if (g_lastRf.hasCode) {
      snprintf(info, sizeof(info), "OK 0x%06lX Te:%uus",
               static_cast<unsigned long>(g_lastRf.code), g_lastRf.teUs);
    } else {
      snprintf(info, sizeof(info), "OK RAW (%u pulses)", g_lastRf.count);
    }
  } else {
    snprintf(info, sizeof(info), "%.2fMHz OOK Listening", rfGetFreqHz() / 1e6f);
  }
  u8g2.drawStr(2, 14, info);
  u8g2.setFont(u8g2_font_6x10_tf);

  u8g2.drawFrame(2, 23, 124, 29);
  constexpr uint8_t GRAPH_X0     = 4;
  constexpr uint8_t GRAPH_BOTTOM = 50;
  constexpr uint8_t GRAPH_MAX_H  = 25;

  for (uint8_t i = 0; i < RF_GRAPH_W; i++) {
    int32_t dbm = g_rfRssiHist[i];
    if (dbm < -110) dbm = -110;
    if (dbm > -20)  dbm = -20;
    uint8_t h = static_cast<uint8_t>(1 + ((dbm + 110) * (GRAPH_MAX_H - 1)) / 90);
    u8g2.drawVLine(GRAPH_X0 + i, GRAPH_BOTTOM - h + 1, h);
  }

  uiDrawFooter(g_hasLastRf ? "[Click] Save  [Hold] Back" : "[Hold] Back");
  u8g2.sendBuffer();
}

void renderRfSlots() {
  uint8_t n = rfGetSlotCount();
  const char* items[RF_MAX_SLOTS + 1];
  for (uint8_t i = 0; i < n; i++) {
    items[i] = rfGetSlot(i)->label;
  }
  items[n] = "< Back";
  uiDrawMenu("433 SLOTS (RAM)", items, n + 1, g_menuIdx, "TX");
}

void renderRfFreq() {
  static char fBuf[RF_FREQ_COUNT][20];
  const char* items[RF_FREQ_COUNT + 1];
  for (uint8_t i = 0; i < RF_FREQ_COUNT; i++) {
    snprintf(fBuf[i], sizeof(fBuf[i]), "%s%.2f MHz",
             (i == rfGetFreqIndex()) ? "* " : "  ",
             RF_FREQ_PRESETS[i] / 1e6f);
    items[i] = fBuf[i];
  }
  items[RF_FREQ_COUNT] = "< Back";
  uiDrawMenu("SELECT FREQ", items, RF_FREQ_COUNT + 1, g_menuIdx);
}

void renderSysInfo() {
  uiDrawHeader("SYSTEM INFO");
  char l1[26], l2[26], l3[26], l4[26];
  snprintf(l1, sizeof(l1), "ESP32-S3 RAM:%luKB",
           static_cast<unsigned long>(ESP.getFreeHeap() / 1024));
  snprintf(l2, sizeof(l2), "OLED:0x%02X SDA21 SCL39", uiGetI2cAddr());
  snprintf(l3, sizeof(l3), "CC1101:%s GDO0:15", rfIsPresent() ? "OK" : "FAIL");
  snprintf(l4, sizeof(l4), "IR TX:37 RX:38");

  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(2, 14, l1);
  u8g2.drawStr(2, 23, l2);
  u8g2.drawStr(2, 32, l3);
  u8g2.drawStr(2, 41, l4);
  u8g2.setFont(u8g2_font_6x10_tf);

  uiDrawFooter("[Click/Hold] Back");
  u8g2.sendBuffer();
}

void renderCurrentScreen() {
  switch (g_state) {
    case STATE_HOME:            renderHome(); break;
    case STATE_IR_MENU:         renderIrMenu(); break;
    case STATE_IR_CAPTURE:      renderIrCapture(); break;
    case STATE_IR_SLOTS:        renderIrSlots(); break;
    case STATE_WIFI_MENU:       renderWifiMenu(); break;
    case STATE_WIFI_SCAN:       renderWifiScan(); break;
    case STATE_WIFI_DETAIL:     renderWifiDetail(); break;
    case STATE_WIFI_SAVED:      renderWifiSaved(); break;
    case STATE_WIFI_CONNECTING: renderWifiConnecting(); break;
    case STATE_WIFI_IP:         renderWifiIp(); break;
    case STATE_WIFI_LAN_SCAN:   renderWifiLanScan(); break;
    case STATE_RF_MENU:         renderRfMenu(); break;
    case STATE_RF_CAPTURE:      renderRfCapture(); break;
    case STATE_RF_SLOTS:        renderRfSlots(); break;
    case STATE_RF_FREQ:         renderRfFreq(); break;
    case STATE_SYS_INFO:        renderSysInfo(); break;
  }
}

// --- Input Handlers ---

void handleInput(const InputEvent& ev) {
  switch (g_state) {
    case STATE_HOME:
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, 4); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx == 0) setState(STATE_IR_MENU);
        else if (g_menuIdx == 1) setState(STATE_WIFI_MENU);
        else if (g_menuIdx == 2) setState(STATE_RF_MENU);
        else if (g_menuIdx == 3) setState(STATE_SYS_INFO);
      }
      break;

    case STATE_IR_MENU:
      if (ev.longPress) { setState(STATE_HOME, 0); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, 3); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx == 0) {
          g_hasLastIr = false;
          irStartCapture();
          setState(STATE_IR_CAPTURE);
        } else if (g_menuIdx == 1) {
          setState(STATE_IR_SLOTS);
        } else {
          setState(STATE_HOME, 0);
        }
      }
      break;

    case STATE_IR_CAPTURE:
      if (ev.longPress) {
        irStopCapture();
        setState(STATE_IR_MENU, 0);
        break;
      }
      if (ev.shortPress && g_hasLastIr) {
        uint8_t idx = irSaveSlot(g_lastIr);
        char msg[24];
        snprintf(msg, sizeof(msg), "Slot %u (%s)", idx + 1, g_lastIr.label);
        uiDrawToast("Saved IR!", msg, 650);
        g_dirty = true;
      }
      break;

    case STATE_IR_SLOTS: {
      uint8_t total = irGetSlotCount() + 1;
      if (ev.longPress) { setState(STATE_IR_MENU, 1); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, total); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx < irGetSlotCount()) {
          const IrSlot* s = irGetSlot(g_menuIdx);
          if (s) {
            uiDrawToast("Sending IR...", s->label, 0);
            irReplay(*s);
            uiDrawToast("IR Sent!", s->label, 500);
          }
          g_dirty = true;
        } else {
          setState(STATE_IR_MENU, 1);
        }
      }
      break;
    }

    case STATE_WIFI_MENU:
      if (ev.longPress) { setState(STATE_HOME, 1); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, 4); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx == 0) {
          wifiStartScan();
          setState(STATE_WIFI_SCAN);
        } else if (g_menuIdx == 1) {
          setState(STATE_WIFI_SAVED);
        } else if (g_menuIdx == 2) {
          setState(STATE_WIFI_IP);
        } else {
          setState(STATE_HOME, 1);
        }
      }
      break;

    case STATE_WIFI_SCAN: {
      if (ev.longPress) {
        wifiCancelScan();
        setState(STATE_WIFI_MENU, 0);
        break;
      }
      if (wifiIsScanning()) break;
      uint8_t n     = wifiGetApCount();
      uint8_t total = n + 2;
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, total); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx < n) {
          g_detailIdx = g_menuIdx;
          setState(STATE_WIFI_DETAIL);
        } else if (g_menuIdx == n) {
          wifiStartScan();
          setState(STATE_WIFI_SCAN);
        } else {
          setState(STATE_WIFI_MENU, 0);
        }
      }
      break;
    }

    case STATE_WIFI_DETAIL:
      if (ev.shortPress || ev.longPress) {
        setState(STATE_WIFI_SCAN, g_detailIdx);
      }
      break;

    case STATE_WIFI_SAVED: {
      uint8_t total = WIFI_CRED_COUNT + 1;
      if (ev.longPress) { setState(STATE_WIFI_MENU, 1); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, total); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx < WIFI_CRED_COUNT) {
          g_connectIdx = g_menuIdx;
          g_connectMs  = millis();
          wifiStartConnect(g_connectIdx);
          setState(STATE_WIFI_CONNECTING);
        } else {
          setState(STATE_WIFI_MENU, 1);
        }
      }
      break;
    }

    case STATE_WIFI_CONNECTING:
      if (ev.longPress) {
        wifiDisconnect();
        setState(STATE_WIFI_SAVED, g_connectIdx);
      }
      break;

    case STATE_WIFI_IP:
      if (ev.longPress) { setState(STATE_WIFI_MENU, 2); break; }
      if (ev.shortPress && wifiIsConnected()) {
        if (lanScanStart()) {
          g_lanRunning = true;
          setState(STATE_WIFI_LAN_SCAN);
        }
      }
      break;

    case STATE_WIFI_LAN_SCAN: {
      if (g_lanRunning) {
        if (ev.longPress) {
          lanScanStop();
          g_lanRunning = false;
          setState(STATE_WIFI_LAN_SCAN, 0);
        }
        break;
      }
      uint8_t n     = lanGetHostCount();
      uint8_t total = n + 2;
      if (ev.longPress) { setState(STATE_WIFI_IP); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, total); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx == n) {
          if (lanScanStart()) {
            g_lanRunning = true;
            g_dirty = true;
          }
        } else if (g_menuIdx == n + 1) {
          setState(STATE_WIFI_IP);
        }
      }
      break;
    }

    case STATE_RF_MENU:
      if (ev.longPress) { setState(STATE_HOME, 2); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, 4); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx == 0) {
          g_hasLastRf = false;
          resetRfGraph();
          rfStartCapture();
          setState(STATE_RF_CAPTURE);
        } else if (g_menuIdx == 1) {
          setState(STATE_RF_SLOTS);
        } else if (g_menuIdx == 2) {
          setState(STATE_RF_FREQ, rfGetFreqIndex());
        } else {
          setState(STATE_HOME, 2);
        }
      }
      break;

    case STATE_RF_CAPTURE:
      if (ev.longPress) {
        rfStopCapture();
        setState(STATE_RF_MENU, 0);
        break;
      }
      if (ev.shortPress && g_hasLastRf) {
        uint8_t idx = rfSaveSlot(g_lastRf);
        char msg[24];
        snprintf(msg, sizeof(msg), "Slot %u (%s)", idx + 1, g_lastRf.label);
        uiDrawToast("Saved 433MHz!", msg, 650);
        g_dirty = true;
      }
      break;

    case STATE_RF_SLOTS: {
      uint8_t total = rfGetSlotCount() + 1;
      if (ev.longPress) { setState(STATE_RF_MENU, 1); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, total); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx < rfGetSlotCount()) {
          const RfSlot* s = rfGetSlot(g_menuIdx);
          if (s) {
            uiDrawToast("Sending 433...", s->label, 0);
            bool ok = rfReplay(*s);
            uiDrawToast(ok ? "433 Sent (x6)!" : "CC1101 Error!", s->label, 500);
          }
          g_dirty = true;
        } else {
          setState(STATE_RF_MENU, 1);
        }
      }
      break;
    }

    case STATE_RF_FREQ: {
      uint8_t total = RF_FREQ_COUNT + 1;
      if (ev.longPress) { setState(STATE_RF_MENU, 2); break; }
      if (ev.delta != 0) { g_menuIdx = wrapIndex(g_menuIdx, ev.delta, total); g_dirty = true; }
      if (ev.shortPress) {
        if (g_menuIdx < RF_FREQ_COUNT) {
          rfSetFreqIndex(g_menuIdx);
        }
        setState(STATE_RF_MENU, 2);
      }
      break;
    }

    case STATE_SYS_INFO:
      if (ev.shortPress || ev.longPress) {
        setState(STATE_HOME, 3);
      }
      break;
  }
}

// --- Background Polling ---

void pollActiveTasks() {
  if (g_state == STATE_IR_CAPTURE) {
    IrSlot captured{};
    if (irPollCapture(captured)) {
      g_lastIr    = captured;
      g_hasLastIr = true;
      g_dirty     = true;
      Serial.printf("[IR] %s (%u pulses)\n", captured.label, captured.count);
    }
    if ((millis() - g_irLastPollUiMs) >= 50) {
      g_irLastPollUiMs = millis();
      bool rxNow = irIsReceiving();
      if (rxNow != g_lastIrRxActive) {
        g_lastIrRxActive = rxNow;
        g_dirty          = true;
      }
    }
  } else if (g_state == STATE_RF_CAPTURE) {
    RfSlot captured{};
    if (rfPollCapture(captured)) {
      g_lastRf    = captured;
      g_hasLastRf = true;
      g_dirty     = true;
      Serial.printf("[RF] %s (%u pulses @ %.2f MHz)\n",
                    captured.label, captured.count, captured.freqHz / 1e6f);
    }
    if (rfIsPresent() && (millis() - g_rfLastSampleMs) >= 50) {
      g_rfLastSampleMs = millis();
      float dbm = rfReadRssiDbm();
      if (dbm < -110.0f) dbm = -110.0f;
      if (dbm > -20.0f)  dbm = -20.0f;
      memmove(&g_rfRssiHist[0], &g_rfRssiHist[1], RF_GRAPH_W - 1);
      g_rfRssiHist[RF_GRAPH_W - 1] = static_cast<int8_t>(dbm);
      g_rfLastRssi = dbm;
      g_dirty      = true;
    }
  } else if (g_state == STATE_WIFI_SCAN && wifiIsScanning()) {
    if (wifiPollScan()) {
      g_menuIdx = 0;
      g_dirty   = true;
      Serial.printf("[WIFI] Scan done: %u APs\n", wifiGetApCount());
    }
  } else if (g_state == STATE_WIFI_CONNECTING) {
    static uint32_t lastSecDraw = 0;
    int8_t res = wifiPollConnect();
    if (res == 1) {
      uiDrawToast("Connected!", WiFi.localIP().toString().c_str(), 700);
      setState(STATE_WIFI_IP);
    } else if (res == -1) {
      uiDrawToast("Connect Failed", WIFI_CREDS[g_connectIdx].ssid, 800);
      setState(STATE_WIFI_SAVED, g_connectIdx);
    } else if ((millis() - lastSecDraw) >= 500) {
      lastSecDraw = millis();
      g_dirty     = true;
    }
  } else if (g_state == STATE_WIFI_LAN_SCAN && g_lanRunning) {
    bool more = lanScanStep();
    if (!more) {
      g_lanRunning = false;
      g_menuIdx    = 0;
      g_dirty      = true;
      Serial.printf("[LAN] Scan done: %u hosts online\n", lanGetHostCount());
    } else if ((lanScanCurrentOctet() % 4) == 0) {
      g_dirty = true;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && (millis() - t0) < 1000) {
    delay(10);
  }

  Serial.println("\n=== Flipper Mini (ESP32-S3) Booting ===");

  inputInit();
  bool oledOk = uiInit();
  irInit();
  wifiAppInit();
  bool rfOk = rfInit();

  Serial.printf("[INIT] OLED(0x%02X)=%s | CC1101=%s | FreeHeap=%lu\n",
                uiGetI2cAddr(), oledOk ? "OK" : "NOT_FOUND",
                rfOk ? "OK" : "FAIL",
                static_cast<unsigned long>(ESP.getFreeHeap()));

  uiDrawToast("FLIPPER MINI", rfOk ? "Ready" : "CC1101 Missing!", 700);
  g_dirty = true;
}

void loop() {
  InputEvent ev = inputPoll();
  if (ev.delta != 0 || ev.shortPress || ev.longPress) {
    handleInput(ev);
  }

  pollActiveTasks();

  if (g_dirty) {
    g_dirty = false;
    renderCurrentScreen();
  }

  delay(5);
}
