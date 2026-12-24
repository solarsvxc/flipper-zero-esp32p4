#include "app_subghz.h"
#include <SPI.h>

namespace {

// CC1101 Command Strobes
constexpr uint8_t STROBE_SRES  = 0x30;
constexpr uint8_t STROBE_SRX   = 0x34;
constexpr uint8_t STROBE_STX   = 0x35;
constexpr uint8_t STROBE_SIDLE = 0x36;
constexpr uint8_t STROBE_SFRX  = 0x3A;
constexpr uint8_t STROBE_SFTX  = 0x3B;
constexpr uint8_t STROBE_SNOP  = 0x3D;

// CC1101 Registers
constexpr uint8_t REG_IOCFG0   = 0x02;
constexpr uint8_t REG_FIFOTHR  = 0x03;
constexpr uint8_t REG_PKTLEN   = 0x06;
constexpr uint8_t REG_PKTCTRL1 = 0x07;
constexpr uint8_t REG_PKTCTRL0 = 0x08;
constexpr uint8_t REG_FSCTRL1  = 0x0B;
constexpr uint8_t REG_FSCTRL0  = 0x0C;
constexpr uint8_t REG_FREQ2    = 0x0D;
constexpr uint8_t REG_FREQ1    = 0x0E;
constexpr uint8_t REG_FREQ0    = 0x0F;
constexpr uint8_t REG_MDMCFG4  = 0x10;
constexpr uint8_t REG_MDMCFG3  = 0x11;
constexpr uint8_t REG_MDMCFG2  = 0x12;
constexpr uint8_t REG_MDMCFG1  = 0x13;
constexpr uint8_t REG_MDMCFG0  = 0x14;
constexpr uint8_t REG_DEVIATN  = 0x15;
constexpr uint8_t REG_MCSM1    = 0x17;
constexpr uint8_t REG_MCSM0    = 0x18;
constexpr uint8_t REG_FOCCFG   = 0x19;
constexpr uint8_t REG_AGCCTRL2 = 0x1B;
constexpr uint8_t REG_AGCCTRL1 = 0x1C;
constexpr uint8_t REG_AGCCTRL0 = 0x1D;
constexpr uint8_t REG_WORCTRL  = 0x20;
constexpr uint8_t REG_FREND1   = 0x21;
constexpr uint8_t REG_FREND0   = 0x22;
constexpr uint8_t REG_FSCAL3   = 0x23;
constexpr uint8_t REG_FSCAL2   = 0x24;
constexpr uint8_t REG_FSCAL1   = 0x25;
constexpr uint8_t REG_FSCAL0   = 0x26;
constexpr uint8_t REG_TEST2    = 0x2C;
constexpr uint8_t REG_TEST1    = 0x2D;
constexpr uint8_t REG_TEST0    = 0x2E;
constexpr uint8_t REG_PATABLE  = 0x3E;

constexpr uint8_t STAT_VERSION = 0x31;
constexpr uint8_t STAT_RSSI    = 0x34;

constexpr uint16_t RF_HIGH_BIT     = 0x8000;
constexpr uint16_t RF_DUR_MASK     = 0x7FFF;
constexpr uint32_t RF_MIN_PULSE_US = 120;
constexpr uint32_t RF_FRAME_GAP_US = 12000;
constexpr uint16_t RF_MIN_PULSES   = 24;

SPIClass    g_ccSpi(FSPI);
SPISettings g_ccSpiSettings(CC_SPI_HZ, MSBFIRST, SPI_MODE0);
bool        g_rfPresent  = false;
uint8_t     g_freqIdx    = 0;

portMUX_TYPE      g_rfMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint16_t g_isrPulses[RF_MAX_PULSES];
volatile uint16_t g_isrCount     = 0;
volatile uint32_t g_isrLastEdge  = 0;
volatile bool     g_isrCapturing = false;
bool              g_rxAttached   = false;

RfSlot   g_slots[RF_MAX_SLOTS];
uint8_t  g_slotCount = 0;
uint8_t  g_nextWrite = 0;
uint32_t g_seqId     = 1;

bool waitMisoLow(uint32_t timeoutUs = 5000) {
  uint32_t t0 = micros();
  while (digitalRead(PIN_CC_MISO) == HIGH) {
    if ((micros() - t0) > timeoutUs) return false;
  }
  return true;
}

uint8_t ccStrobe(uint8_t strobe) {
  g_ccSpi.beginTransaction(g_ccSpiSettings);
  digitalWrite(PIN_CC_CSN, LOW);
  waitMisoLow();
  uint8_t st = g_ccSpi.transfer(strobe);
  digitalWrite(PIN_CC_CSN, HIGH);
  g_ccSpi.endTransaction();
  return st;
}

void ccReset() {
  digitalWrite(PIN_CC_CSN, HIGH);
  delayMicroseconds(5);
  digitalWrite(PIN_CC_CSN, LOW);
  delayMicroseconds(10);
  digitalWrite(PIN_CC_CSN, HIGH);
  delayMicroseconds(45);

  g_ccSpi.beginTransaction(g_ccSpiSettings);
  digitalWrite(PIN_CC_CSN, LOW);
  waitMisoLow();
  g_ccSpi.transfer(STROBE_SRES);
  waitMisoLow(10000);
  digitalWrite(PIN_CC_CSN, HIGH);
  g_ccSpi.endTransaction();
  delay(2);
}

void ccWriteReg(uint8_t reg, uint8_t val) {
  g_ccSpi.beginTransaction(g_ccSpiSettings);
  digitalWrite(PIN_CC_CSN, LOW);
  waitMisoLow();
  g_ccSpi.transfer(reg & 0x3F);
  g_ccSpi.transfer(val);
  digitalWrite(PIN_CC_CSN, HIGH);
  g_ccSpi.endTransaction();
}

uint8_t ccReadStatus(uint8_t reg) {
  g_ccSpi.beginTransaction(g_ccSpiSettings);
  digitalWrite(PIN_CC_CSN, LOW);
  waitMisoLow();
  g_ccSpi.transfer((reg & 0x3F) | 0xC0);
  uint8_t val = g_ccSpi.transfer(0x00);
  digitalWrite(PIN_CC_CSN, HIGH);
  g_ccSpi.endTransaction();
  return val;
}

void ccWriteBurst(uint8_t reg, const uint8_t* buf, size_t len) {
  g_ccSpi.beginTransaction(g_ccSpiSettings);
  digitalWrite(PIN_CC_CSN, LOW);
  waitMisoLow();
  g_ccSpi.transfer((reg & 0x3F) | 0x40);
  for (size_t i = 0; i < len; i++) {
    g_ccSpi.transfer(buf[i]);
  }
  digitalWrite(PIN_CC_CSN, HIGH);
  g_ccSpi.endTransaction();
}

void ccSetFrequencyHz(uint32_t freqHz) {
  uint32_t freqReg = static_cast<uint32_t>((static_cast<uint64_t>(freqHz) << 16) / CC_XOSC_HZ);
  ccWriteReg(REG_FREQ2, (freqReg >> 16) & 0xFF);
  ccWriteReg(REG_FREQ1, (freqReg >> 8) & 0xFF);
  ccWriteReg(REG_FREQ0, freqReg & 0xFF);
}

void ccConfigureOOKAsync(uint32_t freqHz) {
  ccStrobe(STROBE_SIDLE);
  ccWriteReg(REG_IOCFG0,   0x0D);  // Async serial data output on GDO0
  ccWriteReg(REG_FIFOTHR,  0x47);
  ccWriteReg(REG_PKTLEN,   0xFF);
  ccWriteReg(REG_PKTCTRL1, 0x00);
  ccWriteReg(REG_PKTCTRL0, 0x32);  // Asynchronous serial mode, infinite packet
  ccWriteReg(REG_FSCTRL1,  0x06);
  ccWriteReg(REG_FSCTRL0,  0x00);
  ccSetFrequencyHz(freqHz);
  ccWriteReg(REG_MDMCFG4,  0x87);  // ~203 kHz RX BW, ~4.8 kbps
  ccWriteReg(REG_MDMCFG3,  0x83);
  ccWriteReg(REG_MDMCFG2,  0x30);  // ASK/OOK, no preamble/sync
  ccWriteReg(REG_MDMCFG1,  0x22);
  ccWriteReg(REG_MDMCFG0,  0xF8);
  ccWriteReg(REG_DEVIATN,  0x00);
  ccWriteReg(REG_MCSM1,    0x30);
  ccWriteReg(REG_MCSM0,    0x18);  // Auto-calibrate IDLE->RX/TX
  ccWriteReg(REG_FOCCFG,   0x14);
  ccWriteReg(REG_AGCCTRL2, 0x07);  // OOK recommended AGC settings
  ccWriteReg(REG_AGCCTRL1, 0x00);
  ccWriteReg(REG_AGCCTRL0, 0x92);
  ccWriteReg(REG_WORCTRL,  0xFB);
  ccWriteReg(REG_FREND1,   0x56);
  ccWriteReg(REG_FREND0,   0x11);  // Use PATABLE[1] for OOK '1'
  ccWriteReg(REG_FSCAL3,   0xE9);
  ccWriteReg(REG_FSCAL2,   0x2A);
  ccWriteReg(REG_FSCAL1,   0x00);
  ccWriteReg(REG_FSCAL0,   0x1F);
  ccWriteReg(REG_TEST2,    0x81);
  ccWriteReg(REG_TEST1,    0x35);
  ccWriteReg(REG_TEST0,    0x09);

  uint8_t paTable[8] = {0x00, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  ccWriteBurst(REG_PATABLE, paTable, 8);
  ccStrobe(STROBE_SFRX);
  ccStrobe(STROBE_SFTX);
}

void IRAM_ATTR onRfGdo0Edge() {
  uint32_t now   = micros();
  int      level = digitalRead(PIN_CC_GDO0);

  portENTER_CRITICAL_ISR(&g_rfMux);
  if (!g_isrCapturing) {
    if (level == HIGH) {
      g_isrCapturing = true;
      g_isrCount     = 0;
      g_isrLastEdge  = now;
    }
  } else {
    uint32_t dur = now - g_isrLastEdge;
    if (dur > RF_FRAME_GAP_US) {
      if (g_isrCount >= RF_MIN_PULSES) {
        // Complete burst ready; stop overwriting until main loop consumes
        g_isrCapturing = false;
      } else if (level == HIGH) {
        g_isrCount    = 0;
        g_isrLastEdge = now;
      } else {
        g_isrCapturing = false;
      }
    } else if (dur >= RF_MIN_PULSE_US) {
      if (g_isrCount < RF_MAX_PULSES) {
        uint16_t capped = (dur > RF_DUR_MASK) ? RF_DUR_MASK : static_cast<uint16_t>(dur);
        // If current pin is LOW, the pulse that just finished was HIGH
        uint16_t flag = (level == LOW) ? RF_HIGH_BIT : 0;
        uint16_t idx = g_isrCount;
        g_isrPulses[idx] = flag | capped;
        g_isrCount = idx + 1;
      }
      g_isrLastEdge = now;
    }
  }
  portEXIT_CRITICAL_ISR(&g_rfMux);
}

// Attempts EV1527 / PT2262 24-bit OOK decoding from raw HIGH/LOW pulse pairs
void tryDecodeOok24(RfSlot& slot) {
  slot.hasCode = false;
  slot.code    = 0;
  slot.bits    = 0;
  slot.teUs    = 0;

  if (slot.count < 48) return;

  for (uint16_t start = 0; start + 48 <= slot.count; start++) {
    // Expect HIGH followed by LOW
    if ((slot.pulses[start] & RF_HIGH_BIT) == 0) continue;

    uint32_t totalCycle = 0;
    bool     pairValid  = true;
    uint32_t decoded    = 0;

    for (uint8_t b = 0; b < 24; b++) {
      uint16_t pHi = slot.pulses[start + b * 2];
      uint16_t pLo = slot.pulses[start + b * 2 + 1];
      if ((pHi & RF_HIGH_BIT) == 0 || (pLo & RF_HIGH_BIT) != 0) {
        pairValid = false;
        break;
      }
      uint16_t hiUs = pHi & RF_DUR_MASK;
      uint16_t loUs = pLo & RF_DUR_MASK;
      uint32_t sum  = hiUs + loUs;
      if (sum < 400 || sum > 6000) {
        pairValid = false;
        break;
      }
      if (b == 0) {
        totalCycle = sum;
      } else {
        uint32_t avg = totalCycle / b;
        if (sum < (avg * 65) / 100 || sum > (avg * 135) / 100) {
          pairValid = false;
          break;
        }
        totalCycle += sum;
      }

      decoded <<= 1;
      if (hiUs > loUs * 2) {
        decoded |= 1UL;
      } else if (loUs <= hiUs * 2) {
        pairValid = false;
        break;
      }
    }

    if (pairValid) {
      slot.hasCode = true;
      slot.code    = decoded;
      slot.bits    = 24;
      slot.teUs    = static_cast<uint16_t>(totalCycle / (24 * 4));
      return;
    }
  }
}

}  // namespace

bool rfInit() {
  pinMode(PIN_CC_GDO0, INPUT);
  pinMode(PIN_CC_CSN, OUTPUT);
  digitalWrite(PIN_CC_CSN, HIGH);

  g_ccSpi.begin(PIN_CC_SCK, PIN_CC_MISO, PIN_CC_MOSI, -1);

  for (uint8_t i = 0; i < RF_MAX_SLOTS; i++) {
    g_slots[i].used = false;
  }

  ccReset();
  uint8_t ver = ccReadStatus(STAT_VERSION);
  uint8_t st  = ccStrobe(STROBE_SNOP);
  g_rfPresent = !((ver == 0x00 && st == 0x00) || (ver == 0xFF && st == 0xFF)) &&
                (ver == 0x14 || ver == 0x04);

  if (g_rfPresent) {
    ccConfigureOOKAsync(rfGetFreqHz());
    ccStrobe(STROBE_SIDLE);
  }
  return g_rfPresent;
}

bool rfIsPresent() {
  return g_rfPresent;
}

uint8_t rfGetFreqIndex() {
  return g_freqIdx;
}

void rfSetFreqIndex(uint8_t idx) {
  if (idx < RF_FREQ_COUNT) {
    g_freqIdx = idx;
    if (g_rfPresent) {
      ccConfigureOOKAsync(rfGetFreqHz());
      ccStrobe(STROBE_SIDLE);
    }
  }
}

uint32_t rfGetFreqHz() {
  return RF_FREQ_PRESETS[g_freqIdx];
}

void rfStartCapture() {
  if (!g_rfPresent) return;

  rfStopCapture();
  ccConfigureOOKAsync(rfGetFreqHz());
  pinMode(PIN_CC_GDO0, INPUT);
  ccStrobe(STROBE_SRX);

  portENTER_CRITICAL(&g_rfMux);
  g_isrCount     = 0;
  g_isrCapturing = false;
  g_isrLastEdge  = micros();
  portEXIT_CRITICAL(&g_rfMux);

  attachInterrupt(digitalPinToInterrupt(PIN_CC_GDO0), onRfGdo0Edge, CHANGE);
  g_rxAttached = true;
}

void rfStopCapture() {
  if (g_rxAttached) {
    detachInterrupt(digitalPinToInterrupt(PIN_CC_GDO0));
    g_rxAttached = false;
  }
  portENTER_CRITICAL(&g_rfMux);
  g_isrCapturing = false;
  g_isrCount     = 0;
  portEXIT_CRITICAL(&g_rfMux);

  if (g_rfPresent) {
    ccStrobe(STROBE_SIDLE);
  }
}

bool rfPollCapture(RfSlot& out) {
  if (!g_rfPresent) return false;

  uint16_t localCount = 0;

  portENTER_CRITICAL(&g_rfMux);
  bool burstReadyByStop = (!g_isrCapturing && g_isrCount >= RF_MIN_PULSES);
  bool burstTimedOut    = (g_isrCapturing && g_isrCount >= RF_MIN_PULSES &&
                           (micros() - g_isrLastEdge) > RF_FRAME_GAP_US);
  if (burstReadyByStop || burstTimedOut) {
    localCount = g_isrCount;
    for (uint16_t i = 0; i < localCount; i++) {
      out.pulses[i] = g_isrPulses[i];
    }
    g_isrCount     = 0;
    g_isrCapturing = false;
  }
  portEXIT_CRITICAL(&g_rfMux);

  if (localCount < RF_MIN_PULSES) {
    return false;
  }

  out.used   = true;
  out.freqHz = rfGetFreqHz();
  out.count  = localCount;
  tryDecodeOok24(out);
  if (out.hasCode) {
    snprintf(out.label, sizeof(out.label), "OOK %06lX", static_cast<unsigned long>(out.code));
  } else {
    snprintf(out.label, sizeof(out.label), "RAW %up", out.count);
  }
  return true;
}

uint8_t rfSaveSlot(const RfSlot& slot) {
  uint8_t idx = g_nextWrite;
  g_slots[idx] = slot;
  g_slots[idx].used = true;

  if (slot.hasCode) {
    snprintf(g_slots[idx].label, sizeof(g_slots[idx].label),
             "#%lu %06lX", static_cast<unsigned long>(g_seqId), static_cast<unsigned long>(slot.code));
  } else {
    snprintf(g_slots[idx].label, sizeof(g_slots[idx].label),
             "#%lu RAW %up", static_cast<unsigned long>(g_seqId), slot.count);
  }

  g_seqId++;
  g_nextWrite = (g_nextWrite + 1) % RF_MAX_SLOTS;
  if (g_slotCount < RF_MAX_SLOTS) {
    g_slotCount++;
  }
  return idx;
}

uint8_t rfGetSlotCount() {
  return g_slotCount;
}

const RfSlot* rfGetSlot(uint8_t idx) {
  if (idx >= g_slotCount) return nullptr;
  return &g_slots[idx];
}

bool rfReplay(const RfSlot& slot) {
  if (!g_rfPresent || !slot.used || slot.count == 0) return false;

  bool wasAttached = g_rxAttached;
  if (wasAttached) {
    detachInterrupt(digitalPinToInterrupt(PIN_CC_GDO0));
    g_rxAttached = false;
  }

  ccConfigureOOKAsync(slot.freqHz ? slot.freqHz : rfGetFreqHz());
  ccStrobe(STROBE_SIDLE);
  ccWriteReg(REG_IOCFG0, 0x2E);  // High-Z on GDO0 so ESP32 can drive TX data

  pinMode(PIN_CC_GDO0, OUTPUT);
  digitalWrite(PIN_CC_GDO0, LOW);
  ccStrobe(STROBE_STX);
  delayMicroseconds(500);

  for (uint8_t rep = 0; rep < RF_TX_REPEATS; rep++) {
    for (uint16_t i = 0; i < slot.count; i++) {
      bool     hi = (slot.pulses[i] & RF_HIGH_BIT) != 0;
      uint16_t us = slot.pulses[i] & RF_DUR_MASK;
      digitalWrite(PIN_CC_GDO0, hi ? HIGH : LOW);
      if (us > 0) {
        delayMicroseconds(us);
      }
    }
    digitalWrite(PIN_CC_GDO0, LOW);
    delay(10);
  }

  ccStrobe(STROBE_SIDLE);
  pinMode(PIN_CC_GDO0, INPUT);

  if (wasAttached) {
    rfStartCapture();
  }
  return true;
}

float rfReadRssiDbm() {
  if (!g_rfPresent) return -120.0f;
  uint8_t raw = ccReadStatus(STAT_RSSI);
  return (static_cast<float>(static_cast<int8_t>(raw)) / 2.0f) - 74.0f;
}
