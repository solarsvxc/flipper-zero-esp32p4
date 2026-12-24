#pragma once
#include <Arduino.h>
#include "config.h"

/** Represents one captured or decoded infrared signal stored in RAM. */
struct IrSlot {
  bool     used;
  bool     isNec;
  uint8_t  addr;
  uint8_t  cmd;
  uint16_t count;
  uint16_t pulses[IR_MAX_PULSES];  // bit15: 1=MARK(38kHz), 0=SPACE; bits 0..14: us
  char     label[24];
};

/** Configures IR RX input and LEDC 38 kHz TX carrier (off). */
void irInit();

/** Enables IR RX interrupt capture on PIN_IR_RX. */
void irStartCapture();

/** Disables IR RX interrupt capture. */
void irStopCapture();

/** Polls for a completed IR frame; returns true and populates out if captured. */
bool irPollCapture(IrSlot& out);

/** Returns true if 38 kHz IR carrier is currently being received (active-LOW). */
bool irIsReceiving();

/** Saves an IR slot into the circular RAM buffer and returns its index. */
uint8_t irSaveSlot(const IrSlot& slot);

/** Returns number of saved IR slots currently in RAM. */
uint8_t irGetSlotCount();

/** Returns pointer to saved IR slot at idx (0..count-1), or nullptr. */
const IrSlot* irGetSlot(uint8_t idx);

/** Transmits the IR signal stored in slot via 38 kHz LEDC on PIN_IR_TX. */
void irReplay(const IrSlot& slot);
