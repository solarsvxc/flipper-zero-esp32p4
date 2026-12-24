#pragma once
#include <Arduino.h>
#include "config.h"

/** Represents one captured 433 MHz OOK signal stored in RAM. */
struct RfSlot {
  bool     used;
  bool     hasCode;
  uint32_t code;
  uint8_t  bits;
  uint16_t teUs;
  uint32_t freqHz;
  uint16_t count;
  uint16_t pulses[RF_MAX_PULSES];  // bit15: 1=HIGH, 0=LOW; bits 0..14: us
  char     label[24];
};

/** Initializes SPI bus and probes CC1101 chip presence. */
bool rfInit();

/** Returns true if CC1101 responded with valid VERSION (0x14 or 0x04). */
bool rfIsPresent();

/** Gets or sets active Sub-GHz frequency preset index (0..RF_FREQ_COUNT-1). */
uint8_t  rfGetFreqIndex();
void     rfSetFreqIndex(uint8_t idx);
uint32_t rfGetFreqHz();

/** Starts OOK asynchronous RX capture on GDO0 (GPIO15). */
void rfStartCapture();

/** Stops RX capture and places CC1101 in IDLE. */
void rfStopCapture();

/** Polls for a completed 433 MHz OOK burst; returns true if captured. */
bool rfPollCapture(RfSlot& out);

/** Reads instantaneous RSSI in dBm from CC1101 while in RX mode. */
float rfReadRssiDbm();

/** Saves an RF slot into the circular RAM buffer and returns its index. */
uint8_t rfSaveSlot(const RfSlot& slot);

/** Returns number of saved RF slots in RAM. */
uint8_t rfGetSlotCount();

/** Returns pointer to saved RF slot at idx (0..count-1), or nullptr. */
const RfSlot* rfGetSlot(uint8_t idx);

/** Replays the captured OOK signal via CC1101 GDO0 Async TX mode. */
bool rfReplay(const RfSlot& slot);
