#include <Arduino.h>
#include <SPI.h>
#include <SmartRC_CC1101.h>

#if !CONFIG_IDF_TARGET_ESP32S3
#error "Select an ESP32-S3 board before compiling."
#endif

constexpr uint8_t CC1101_CSN = 5;
constexpr uint8_t CC1101_SCK = 15;
constexpr uint8_t CC1101_MOSI = 7;
constexpr uint8_t CC1101_MISO = 16;
constexpr float TEST_FREQUENCY_MHZ = 433.92f;
constexpr uint8_t MARCSTATE_RX = 0x0D;

constexpr int decodeRssi(uint8_t raw) {
  return raw >= 128 ? (static_cast<int>(raw) - 256) / 2 - 74
                    : static_cast<int>(raw) / 2 - 74;
}

static_assert(decodeRssi(0x00) == -74, "RSSI conversion changed.");
static_assert(decodeRssi(0x0E) == -67, "RSSI conversion changed.");

SmartRC_CC1101 radio;

bool cc1101MisoReady() {
  SPI.begin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, -1);
  digitalWrite(CC1101_CSN, HIGH);
  delayMicroseconds(40);
  digitalWrite(CC1101_CSN, LOW);

  const uint32_t startedAt = millis();
  while (digitalRead(CC1101_MISO) == HIGH && millis() - startedAt < 20) delay(1);
  const bool ready = digitalRead(CC1101_MISO) == LOW;
  digitalWrite(CC1101_CSN, HIGH);
  return ready;
}

void printHexRegister(const char *name, uint8_t value) {
  Serial.printf("%-9s = 0x%02X\n", name, value);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  radio.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CSN);
  Serial.println("CC1101 register test: SCK=15, MISO=16, MOSI=7, CSN=5");
  if (!cc1101MisoReady()) {
    Serial.println("FAIL: MISO stayed HIGH after CSN went LOW. Check CC1101 power and MISO wiring.");
    while (true) delay(1000);
  }

  Serial.println("PASS: MISO ready handshake completed.");
  radio.Init();

  const uint8_t partNumber = radio.SpiReadStatus(CC1101_PARTNUM);
  const uint8_t version = radio.SpiReadStatus(CC1101_VERSION);
  printHexRegister("PARTNUM", partNumber);
  printHexRegister("VERSION", version);

  if (partNumber == 0xFF || version == 0x00 || version == 0xFF) {
    Serial.println("FAIL: invalid register values. Check 3.3 V, GND and SPI wiring.");
    while (true) delay(1000);
  }

  Serial.println("PASS: CC1101 register reads are plausible.");
  radio.setMHZ(TEST_FREQUENCY_MHZ);
  radio.setRxBW(256.0f);
  radio.setDRate(50.0f);
  radio.setModulation(2);
  radio.setPktFormat(3);
  radio.SetRx();
  delay(20);

  printHexRegister("FREQ2", radio.SpiReadReg(CC1101_FREQ2));
  printHexRegister("FREQ1", radio.SpiReadReg(CC1101_FREQ1));
  printHexRegister("FREQ0", radio.SpiReadReg(CC1101_FREQ0));
  Serial.println("MARCSTATE,RSSI_raw,RSSI_dBm,status");
}

void loop() {
  const uint8_t state = radio.SpiReadStatus(CC1101_MARCSTATE) & 0x1F;
  const uint8_t rawRssi = radio.SpiReadStatus(CC1101_RSSI);

  Serial.printf("0x%02X,0x%02X,%d,%s\n", state, rawRssi,
                decodeRssi(rawRssi),
                state == MARCSTATE_RX ? "RX" : "NOT_RX");
  delay(250);
}
