#ifndef HL_BLE_ADV_H
#define HL_BLE_ADV_H

#include <Arduino.h>

// ==========================================================
// BLE advertiser for the Apple pairing simulation.
//
// This is the only code in the tree that makes the BLE controller transmit.
// It is deliberately a small, explicit API: start with a caller-supplied raw
// advertisement, stop when asked. The caller (Apple Sim) decides when, for how
// long, and for which model; nothing here loops or rotates payloads.
//
// Scanning and advertising share the controller, so start() stops the scan
// first. The scan is not restarted automatically: the caller decides whether
// the next screen wants it.
// ==========================================================

bool bleAdvStart(const uint8_t* data, size_t len);
void bleAdvStop();
bool bleAdvRunning();

#endif
