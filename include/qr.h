#ifndef HL_QR_H
#define HL_QR_H

#include <Arduino.h>

// Draw the given text as a QR code, centred on the OLED.
// The whole panel is filled white so the symbol gets a quiet zone, and the
// modules are drawn black: standard polarity, which every scanner accepts.
void drawQrCode(const char* text);

#endif