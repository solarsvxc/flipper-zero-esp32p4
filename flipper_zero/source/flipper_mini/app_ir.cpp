#include "app_ir.h"

namespace {

portMUX_TYPE g_irMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint16_t g_isrPulses[IR_MAX_PULSES];
volatile uint16_t g_isrCount     = 0;
volatile uint32_t g_isrLastEdge  = 0;
volatile bool     g_isrCapturing = false;
bool              g_rxAttached   = false;

IrSlot  g_slots[IR_MAX_SLOTS];
uint8_t g_slotCount = 0;
uint8_t g_nextWrite = 0;
uint32_t g_seqId    = 1;

constexpr uint16_t IR_MARK_BIT = 0x8000;
constexpr uint16_t IR_DUR_MASK = 0x7FFF;

void IRAM_ATTR onIrRxEdge() {
  uint32_t now   = micros();
  int      level = digitalRead(PIN_IR_RX);  // LOW = 38kHz mark active, HIGH = space

  portENTER_CRITICAL_ISR(&g_irMux);
  if (!g_isrCapturing) {
    if (level == LOW) {
      g_isrCapturing = true;
      g_isrCount     = 0;
      g_isrLastEdge  = now;
    }
  } else {
    uint32_t dur = now - g_isrLastEdge;
    if (dur > IR_FRAME_GAP_US) {
      if (level == LOW) {
        g_isrCount    = 0;
        g_isrLastEdge = now;
      } else {
        g_isrCapturing = false;
      }
    } else if (dur >= 50) {
      if (g_isrCount < IR_MAX_PULSES) {
        uint16_t capped = (dur > IR_DUR_MASK) ? IR_DUR_MASK : static_cast<uint16_t>(dur);
        // level == HIGH means the pulse that just ended was LOW (MARK)
        uint16_t flag = (level == HIGH) ? IR_MARK_BIT : 0;
        uint16_t idx = g_isrCount;
        g_isrPulses[idx] = flag | capped;
        g_isrCount = idx + 1;
      }
      g_isrLastEdge = now;
    }
  }
  portEXIT_CRITICAL_ISR(&g_irMux);
}

bool inRange(uint32_t val, uint32_t target, uint32_t tolPct = 35) {
  uint32_t margin = (target * tolPct) / 100;
  return (val >= target - margin) && (val <= target + margin);
}

void tryDecodeNec(IrSlot& slot) {
  slot.isNec = false;
  slot.addr  = 0;
  slot.cmd   = 0;

  if (slot.count < 67) return;

  uint16_t hdrMark  = slot.pulses[0] & IR_DUR_MASK;
  uint16_t hdrSpace = slot.pulses[1] & IR_DUR_MASK;
  bool     hdrMOk   = (slot.pulses[0] & IR_MARK_BIT) != 0;
  bool     hdrSOk   = (slot.pulses[1] & IR_MARK_BIT) == 0;
  if (!hdrMOk || !hdrSOk) return;
  if (!inRange(hdrMark, 9000, 30) || !inRange(hdrSpace, 4500, 30)) return;

  uint32_t data = 0;
  for (int bit = 0; bit < 32; bit++) {
    uint16_t mk = slot.pulses[2 + bit * 2] & IR_DUR_MASK;
    uint16_t sp = slot.pulses[3 + bit * 2] & IR_DUR_MASK;
    if (!inRange(mk, 560, 45)) return;
    if (inRange(sp, 1690, 35)) {
      data |= (1UL << bit);
    } else if (!inRange(sp, 560, 45)) {
      return;
    }
  }

  slot.isNec = true;
  slot.addr  = static_cast<uint8_t>(data & 0xFF);
  slot.cmd   = static_cast<uint8_t>((data >> 16) & 0xFF);
}

}  // namespace

void irInit() {
  pinMode(PIN_IR_RX, INPUT_PULLUP);
  ledcAttach(PIN_IR_TX, IR_CARRIER_HZ, IR_LEDC_RES);
  ledcWrite(PIN_IR_TX, 0);

  for (uint8_t i = 0; i < IR_MAX_SLOTS; i++) {
    g_slots[i].used = false;
  }
}

void irStartCapture() {
  portENTER_CRITICAL(&g_irMux);
  g_isrCount     = 0;
  g_isrCapturing = false;
  g_isrLastEdge  = micros();
  portEXIT_CRITICAL(&g_irMux);

  if (!g_rxAttached) {
    attachInterrupt(digitalPinToInterrupt(PIN_IR_RX), onIrRxEdge, CHANGE);
    g_rxAttached = true;
  }
}

void irStopCapture() {
  if (g_rxAttached) {
    detachInterrupt(digitalPinToInterrupt(PIN_IR_RX));
    g_rxAttached = false;
  }
  portENTER_CRITICAL(&g_irMux);
  g_isrCapturing = false;
  g_isrCount     = 0;
  portEXIT_CRITICAL(&g_irMux);
}

bool irPollCapture(IrSlot& out) {
  uint16_t localCount = 0;

  portENTER_CRITICAL(&g_irMux);
  if (g_isrCapturing && g_isrCount > 0 && (micros() - g_isrLastEdge) > IR_FRAME_GAP_US) {
    localCount = g_isrCount;
    for (uint16_t i = 0; i < localCount; i++) {
      out.pulses[i] = g_isrPulses[i];
    }
    g_isrCount     = 0;
    g_isrCapturing = false;
  }
  portEXIT_CRITICAL(&g_irMux);

  if (localCount < 4) {
    return false;
  }

  out.used  = true;
  out.count = localCount;
  tryDecodeNec(out);
  if (out.isNec) {
    snprintf(out.label, sizeof(out.label), "NEC %02X:%02X", out.addr, out.cmd);
  } else {
    snprintf(out.label, sizeof(out.label), "RAW %up", out.count);
  }
  return true;
}

bool irIsReceiving() {
  return digitalRead(PIN_IR_RX) == LOW;
}

uint8_t irSaveSlot(const IrSlot& slot) {
  uint8_t idx = g_nextWrite;
  g_slots[idx] = slot;
  g_slots[idx].used = true;

  if (slot.isNec) {
    snprintf(g_slots[idx].label, sizeof(g_slots[idx].label),
             "#%lu NEC %02X:%02X", static_cast<unsigned long>(g_seqId), slot.addr, slot.cmd);
  } else {
    snprintf(g_slots[idx].label, sizeof(g_slots[idx].label),
             "#%lu RAW %up", static_cast<unsigned long>(g_seqId), slot.count);
  }

  g_seqId++;
  g_nextWrite = (g_nextWrite + 1) % IR_MAX_SLOTS;
  if (g_slotCount < IR_MAX_SLOTS) {
    g_slotCount++;
  }
  return idx;
}

uint8_t irGetSlotCount() {
  return g_slotCount;
}

const IrSlot* irGetSlot(uint8_t idx) {
  if (idx >= g_slotCount) return nullptr;
  return &g_slots[idx];
}

void irReplay(const IrSlot& slot) {
  if (!slot.used || slot.count == 0) return;

  bool wasAttached = g_rxAttached;
  if (wasAttached) {
    detachInterrupt(digitalPinToInterrupt(PIN_IR_RX));
    g_rxAttached = false;
  }

  for (uint16_t i = 0; i < slot.count; i++) {
    bool     isMark = (slot.pulses[i] & IR_MARK_BIT) != 0;
    uint16_t us     = slot.pulses[i] & IR_DUR_MASK;
    ledcWrite(PIN_IR_TX, isMark ? IR_DUTY_ON : 0);
    if (us > 0) {
      delayMicroseconds(us);
    }
  }
  ledcWrite(PIN_IR_TX, 0);

  if (wasAttached) {
    irStartCapture();
  }
}
