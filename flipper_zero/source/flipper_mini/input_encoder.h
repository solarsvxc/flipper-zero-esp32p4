#pragma once
#include <Arduino.h>

/** Encapsulates rotary detent movement and debounced button events for one poll cycle. */
struct InputEvent {
  int8_t delta;
  bool   shortPress;
  bool   longPress;
};

/** Initializes encoder GPIO interrupts and switch debounce state. */
void inputInit();

/** Polls accumulated encoder detents and switch press/long-press events. */
InputEvent inputPoll();
