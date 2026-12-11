#ifndef HL_OOK_H
#define HL_OOK_H

#include <Arduino.h>
#include "types.h"

// Edge capture: ISR plus ring buffer
void rawEdgeIsr();
void rawArm();
void rawDisarm();

// Copy one burst of edges into a record slot
void storeFrame(int slot, const uint16_t* edges, uint16_t count);

// Same remote? Only the common prefix is compared, lengths may differ
bool frameMatches(const RawFrame& frame, const uint16_t* candidate, uint16_t count);

// Cut complete bursts out of the ring buffer (>BURST_GAP_US silence separates them)
void scanRawBuffer();

// Find the sync header inside a burst and decode it for display
bool decodeFrameGuess(const RawFrame& frame, uint32_t& code, int& bits);

// Verbatim replay of one record
void replayFrame(int index);

// Noise watchdog and auto scan
void guardNoise();
void updateAutoScan();

#endif
