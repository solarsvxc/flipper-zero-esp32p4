#include "input_encoder.h"
#include "config.h"

namespace {

// 4-bit quadrature transition table: index = (prevAB << 2) | currAB
constexpr int8_t ENC_TABLE[16] = {
   0, -1, +1,  0,
  +1,  0,  0, -1,
  -1,  0,  0, +1,
   0, +1, -1,  0
};

portMUX_TYPE g_encMux = portMUX_INITIALIZER_UNLOCKED;
volatile int32_t g_rawCount = 0;
volatile uint8_t g_prevAB   = 0;

int32_t  g_lastDetentRaw = 0;
bool     g_swLastRaw     = HIGH;
bool     g_swStable      = HIGH;
uint32_t g_swLastChange  = 0;
uint32_t g_swPressedAt   = 0;
bool     g_swLongFired   = false;

void IRAM_ATTR onEncoderEdge() {
  uint8_t a = static_cast<uint8_t>(digitalRead(PIN_ENC_A));
  uint8_t b = static_cast<uint8_t>(digitalRead(PIN_ENC_B));
  uint8_t currAB = (a << 1) | b;

  portENTER_CRITICAL_ISR(&g_encMux);
  uint8_t idx = (g_prevAB << 2) | currAB;
  g_rawCount += ENC_TABLE[idx];
  g_prevAB = currAB;
  portEXIT_CRITICAL_ISR(&g_encMux);
}

int32_t readRawCount() {
  portENTER_CRITICAL(&g_encMux);
  int32_t val = g_rawCount;
  portEXIT_CRITICAL(&g_encMux);
  return val;
}

}  // namespace

void inputInit() {
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);

  g_prevAB = (static_cast<uint8_t>(digitalRead(PIN_ENC_A)) << 1) |
             static_cast<uint8_t>(digitalRead(PIN_ENC_B));
  g_swLastRaw = g_swStable = digitalRead(PIN_ENC_SW);

  attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), onEncoderEdge, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), onEncoderEdge, CHANGE);
}

InputEvent inputPoll() {
  InputEvent ev{0, false, false};

  int32_t raw  = readRawCount();
  int32_t diff = raw - g_lastDetentRaw;
  if (diff >= ENC_STEPS_PER_DETENT || diff <= -ENC_STEPS_PER_DETENT) {
    int32_t detents = diff / ENC_STEPS_PER_DETENT;
    g_lastDetentRaw += detents * ENC_STEPS_PER_DETENT;
    if (detents > 127) detents = 127;
    if (detents < -127) detents = -127;
    ev.delta = static_cast<int8_t>(detents);
  }

  bool rawSw = digitalRead(PIN_ENC_SW);
  uint32_t now = millis();

  if (rawSw != g_swLastRaw) {
    g_swLastRaw = rawSw;
    g_swLastChange = now;
  }

  if ((now - g_swLastChange) >= SW_DEBOUNCE_MS && rawSw != g_swStable) {
    g_swStable = rawSw;
    if (g_swStable == LOW) {
      g_swPressedAt = now;
      g_swLongFired = false;
    } else if (!g_swLongFired) {
      ev.shortPress = true;
    }
  }

  if (g_swStable == LOW && !g_swLongFired && (now - g_swPressedAt) >= SW_LONG_PRESS_MS) {
    g_swLongFired = true;
    ev.longPress = true;
  }

  return ev;
}
