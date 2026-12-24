#pragma once
#include <Arduino.h>
#include <U8g2lib.h>

/** Global SH1106 128x64 I2C display driver instance. */
extern U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2;

/** Initializes Wire on PIN_OLED_SDA/SCL, probes 0x3C/0x3D, and starts U8g2. */
bool uiInit();

/** Returns true if an OLED responded during uiInit(). */
bool uiIsReady();

/** Returns detected 7-bit I2C address (0x3C or 0x3D), or 0 if not found. */
uint8_t uiGetI2cAddr();

/** Clears buffer and draws top title bar with optional right-aligned badge. */
void uiDrawHeader(const char* title, const char* rightBadge = nullptr);

/** Draws a scrollable 4-row menu with inverted selection highlight. */
void uiDrawMenu(const char* title, const char* const* items, uint8_t count,
                uint8_t selected, const char* rightBadge = nullptr);

/** Draws a centered two-line modal toast and holds for durationMs. */
void uiDrawToast(const char* line1, const char* line2 = nullptr, uint16_t durationMs = 700);

/** Draws a compact footer hint at the bottom of the screen. */
void uiDrawFooter(const char* text);
