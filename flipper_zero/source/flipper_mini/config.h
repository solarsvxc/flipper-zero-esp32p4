#pragma once
#include <Arduino.h>

// ============================================================================
// Flipper Mini (ESP32-S3-DevKitC-N16R8) Hardware Pinout & Configuration
// Matches hardware/flipper_zero.kicad_sch + user overrides:
//   - OLED 1.3" SH1106 I2C on freed 900MHz CC1101 pins (GPIO21, GPIO39)
//   - Build with PSRAM: Disabled so GPIO37 (IR_TX) is free from OPI PSRAM
// ============================================================================

// --- OLED 1.3" SH1106 I2C ---
constexpr uint8_t  PIN_OLED_SDA = 21;
constexpr uint8_t  PIN_OLED_SCL = 39;
constexpr uint32_t OLED_I2C_HZ  = 400000;

// --- Rotary Encoder (PEC11R-4015F-S0024) ---
constexpr uint8_t  PIN_ENC_A             = 41;
constexpr uint8_t  PIN_ENC_B             = 42;
constexpr uint8_t  PIN_ENC_SW            = 40;
constexpr int32_t  ENC_STEPS_PER_DETENT  = 4;
constexpr uint32_t SW_DEBOUNCE_MS        = 30;
constexpr uint32_t SW_LONG_PRESS_MS      = 700;

// --- Infrared (A73B Transmitter + 38kHz Receiver) ---
constexpr uint8_t  PIN_IR_TX        = 37;
constexpr uint8_t  PIN_IR_RX        = 38;
constexpr uint32_t IR_CARRIER_HZ    = 38000;
constexpr uint8_t  IR_LEDC_RES      = 8;
constexpr uint8_t  IR_DUTY_ON       = 85;   // ~33% duty (85/255)
constexpr uint16_t IR_MAX_PULSES    = 256;
constexpr uint32_t IR_FRAME_GAP_US  = 15000;
constexpr uint8_t  IR_MAX_SLOTS     = 8;

// --- CC1101 433 MHz (Ebyte E07-400M10S) ---
constexpr uint8_t  PIN_CC_GDO0      = 15;
constexpr uint8_t  PIN_CC_CSN       = 13;
constexpr uint8_t  PIN_CC_SCK       = 10;
constexpr uint8_t  PIN_CC_MOSI      = 11;
constexpr uint8_t  PIN_CC_MISO      = 12;
constexpr uint32_t CC_SPI_HZ        = 4000000;
constexpr uint32_t CC_XOSC_HZ       = 26000000;
constexpr uint16_t RF_MAX_PULSES    = 300;
constexpr uint8_t  RF_MAX_SLOTS     = 8;
constexpr uint8_t  RF_TX_REPEATS    = 6;

// --- Sub-GHz Frequency Presets ---
constexpr uint32_t RF_FREQ_PRESETS[] = {
  433920000UL,
  433420000UL,
  315000000UL
};
constexpr uint8_t RF_FREQ_COUNT = sizeof(RF_FREQ_PRESETS) / sizeof(RF_FREQ_PRESETS[0]);

// --- Saved WiFi Credentials (edit these for your networks) ---
struct WifiCred {
  const char* ssid;
  const char* pass;
};

static const WifiCred WIFI_CREDS[] = {
  { "YourWiFi_1", "password1" },
  { "YourWiFi_2", "password2" },
  { "PhoneHotspot", "12345678" }
};
constexpr uint8_t WIFI_CRED_COUNT = sizeof(WIFI_CREDS) / sizeof(WIFI_CREDS[0]);
