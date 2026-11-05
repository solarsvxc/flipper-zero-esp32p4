#include <Arduino.h>
#include <SmartRC_CC1101.h>

#if !CONFIG_IDF_TARGET_ESP32S3
#error "Select an ESP32-S3 board before compiling."
#endif

constexpr uint8_t CC1101_CSN = 5;
constexpr uint8_t CC1101_SCK = 15;
constexpr uint8_t CC1101_MOSI = 7;
constexpr uint8_t CC1101_MISO = 16;
constexpr float TEST_FREQUENCY_MHZ = 433.92f;
constexpr uint32_t REPORT_INTERVAL_MS = 50;
constexpr int EMPTY_PEAK_DBM = -200;
static_assert(EMPTY_PEAK_DBM < -138, "Peak sentinel must be below the CC1101 RSSI range.");

SmartRC_CC1101 radio;

void setup() {
  Serial.begin(115200);
  delay(1000);

  radio.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CSN);
  radio.Init();

  if (!radio.getCC1101()) {
    Serial.println("FAIL: CC1101 not found. Run the SPI test first.");
    while (true) delay(1000);
  }

  radio.setMHZ(TEST_FREQUENCY_MHZ);
  radio.setRxBW(812.50f);
  radio.SetRx();
  Serial.println("CC1101 peak RSSI test at 433.92 MHz; open Serial Plotter.");
}

void loop() {
  static uint32_t lastReport = millis();
  static int peakRssi = EMPTY_PEAK_DBM;

  peakRssi = max(peakRssi, radio.getRssi());
  if (millis() - lastReport >= REPORT_INTERVAL_MS) {
    Serial.printf("RSSI_peak_dBm:%d\n", peakRssi);
    peakRssi = EMPTY_PEAK_DBM;
    lastReport = millis();
  }
}
