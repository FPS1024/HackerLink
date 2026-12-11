#ifndef HL_QR_H
#define HL_QR_H

#include <Arduino.h>

// ==========================================================
// QR rendering.
//
// qrcodegen (src/qrcodegen.cpp, MIT, by Project Nayuki) encodes at runtime, so
// any string can be shown. The one symbol the firmware needs is the
// "WIFI:T:WPA;S:...;P:...;;" join QR of access point mode.
//
// Both draw a dark-on-light symbol on a full white sheet, which gives the symbol
// a real quiet zone and the standard polarity every scanner expects.
// ==========================================================

// Encode and draw a symbol, as large as the panel allows.
void drawQrPayload(const char* text);

#endif