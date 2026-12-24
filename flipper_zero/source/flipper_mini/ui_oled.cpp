#include "ui_oled.h"
#include "config.h"
#include <Wire.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

namespace {

bool    g_oledReady = false;
uint8_t g_i2cAddr   = 0;

uint8_t probeOledAddress() {
  const uint8_t candidates[2] = {0x3C, 0x3D};
  for (uint8_t addr : candidates) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      return addr;
    }
  }
  return 0;
}

}  // namespace

bool uiInit() {
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL, OLED_I2C_HZ);
  delay(20);

  g_i2cAddr = probeOledAddress();
  if (g_i2cAddr == 0) {
    // Fallback to 0x3C so U8g2 does not hang if display powers up slightly late
    u8g2.setI2CAddress(0x3C << 1);
    g_oledReady = false;
  } else {
    u8g2.setI2CAddress(g_i2cAddr << 1);
    g_oledReady = true;
  }

  u8g2.begin();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.setFontPosTop();
  return g_oledReady;
}

bool uiIsReady() {
  return g_oledReady;
}

uint8_t uiGetI2cAddr() {
  return g_i2cAddr;
}

void uiDrawHeader(const char* title, const char* rightBadge) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.setFontPosTop();
  u8g2.setDrawColor(1);
  u8g2.drawBox(0, 0, 128, 12);

  u8g2.setDrawColor(0);
  u8g2.drawStr(3, 1, title ? title : "");
  if (rightBadge && rightBadge[0] != '\0') {
    int w = u8g2.getStrWidth(rightBadge);
    u8g2.drawStr(125 - w, 1, rightBadge);
  }
  u8g2.setDrawColor(1);
}

void uiDrawMenu(const char* title, const char* const* items, uint8_t count,
                uint8_t selected, const char* rightBadge) {
  uiDrawHeader(title, rightBadge);
  if (count == 0) {
    u8g2.drawStr(4, 28, "(Empty)");
    u8g2.sendBuffer();
    return;
  }

  if (selected >= count) {
    selected = count - 1;
  }

  constexpr uint8_t MAX_VISIBLE = 4;
  constexpr uint8_t ROW_H       = 12;
  constexpr uint8_t START_Y     = 14;

  uint8_t windowStart = 0;
  if (selected >= MAX_VISIBLE) {
    windowStart = selected - MAX_VISIBLE + 1;
  }

  for (uint8_t i = 0; i < MAX_VISIBLE; i++) {
    uint8_t idx = windowStart + i;
    if (idx >= count) break;

    uint8_t y = START_Y + i * ROW_H;
    if (idx == selected) {
      u8g2.setDrawColor(1);
      u8g2.drawBox(0, y, 124, ROW_H);
      u8g2.setDrawColor(0);
      u8g2.drawStr(4, y + 1, items[idx]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.setDrawColor(1);
      u8g2.drawStr(4, y + 1, items[idx]);
    }
  }

  // Scrollbar on right edge when items overflow 4 rows
  if (count > MAX_VISIBLE) {
    constexpr uint8_t TRACK_Y = 14;
    constexpr uint8_t TRACK_H = 48;
    u8g2.drawFrame(125, TRACK_Y, 3, TRACK_H);
    uint8_t barH = (TRACK_H * MAX_VISIBLE) / count;
    if (barH < 6) barH = 6;
    uint8_t maxOffset = count - MAX_VISIBLE;
    uint8_t barY = TRACK_Y + ((TRACK_H - barH) * windowStart) / maxOffset;
    u8g2.drawBox(125, barY, 3, barH);
  }

  u8g2.sendBuffer();
}

void uiDrawFooter(const char* text) {
  u8g2.setDrawColor(1);
  u8g2.drawHLine(0, 53, 128);
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(2, 55, text ? text : "");
  u8g2.setFont(u8g2_font_6x10_tf);
}

void uiDrawToast(const char* line1, const char* line2, uint16_t durationMs) {
  u8g2.clearBuffer();
  u8g2.setDrawColor(1);
  u8g2.drawRFrame(4, 12, 120, 40, 3);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.setFontPosTop();

  if (line1) {
    int w1 = u8g2.getStrWidth(line1);
    int x1 = (128 - w1) / 2;
    if (x1 < 6) x1 = 6;
    u8g2.drawStr(x1, line2 ? 20 : 27, line1);
  }
  if (line2) {
    int w2 = u8g2.getStrWidth(line2);
    int x2 = (128 - w2) / 2;
    if (x2 < 6) x2 = 6;
    u8g2.drawStr(x2, 34, line2);
  }
  u8g2.sendBuffer();
  if (durationMs > 0) {
    delay(durationMs);
  }
}
