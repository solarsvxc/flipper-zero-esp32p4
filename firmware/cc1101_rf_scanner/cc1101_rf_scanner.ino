#include <Arduino.h>
#include <SmartRC_CC1101.h>

#if !CONFIG_IDF_TARGET_ESP32S3
#error "Select an ESP32-S3 board before compiling."
#endif

constexpr uint8_t CC1101_CSN = 5;
constexpr uint8_t CC1101_SCK = 15;
constexpr uint8_t CC1101_MOSI = 7;
constexpr uint8_t CC1101_MISO = 16;

constexpr uint32_t SCAN_START_KHZ = 433050;
constexpr uint32_t SCAN_STOP_KHZ = 434790;
constexpr uint16_t SCAN_STEP_KHZ = 10;
constexpr float RX_BANDWIDTH_KHZ = 256.0f;
constexpr uint8_t RSSI_SETTLE_MS = 2;
constexpr int SIGNAL_THRESHOLD_DBM = -75;
constexpr int EMPTY_RSSI_DBM = -200;

static_assert(SCAN_START_KHZ < SCAN_STOP_KHZ, "Scan range must increase.");
static_assert(SCAN_STEP_KHZ > 0, "Scan step must be positive.");
static_assert(SCAN_START_KHZ >= 387000 && SCAN_STOP_KHZ <= 464000,
              "This scan must stay inside the CC1101 433 MHz band.");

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

  radio.setRxBW(RX_BANDWIDTH_KHZ);
  radio.setDRate(50.0f);
  Serial.println("CC1101 receive-only RF scanner");
  Serial.printf("Range: %.3f-%.3f MHz, step: %u kHz, threshold: %d dBm\n",
                SCAN_START_KHZ / 1000.0f, SCAN_STOP_KHZ / 1000.0f,
                SCAN_STEP_KHZ, SIGNAL_THRESHOLD_DBM);
  Serial.println("sweep,peak_mhz,peak_rssi_dbm,status");
}

void loop() {
  static uint32_t sweep = 0;
  uint32_t peakFrequencyKhz = SCAN_START_KHZ;
  int peakRssi = EMPTY_RSSI_DBM;

  for (uint32_t frequencyKhz = SCAN_START_KHZ;
       frequencyKhz <= SCAN_STOP_KHZ;
       frequencyKhz += SCAN_STEP_KHZ) {
    radio.SetRx(frequencyKhz / 1000.0f);
    delay(RSSI_SETTLE_MS);

    const int rssi = radio.getRssi();
    if (rssi > peakRssi) {
      peakRssi = rssi;
      peakFrequencyKhz = frequencyKhz;
    }
  }

  ++sweep;
  Serial.printf("%lu,%.3f,%d,%s\n", static_cast<unsigned long>(sweep),
                peakFrequencyKhz / 1000.0f, peakRssi,
                peakRssi >= SIGNAL_THRESHOLD_DBM ? "SIGNAL" : "quiet");
}
