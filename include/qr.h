#ifndef HL_QR_H
#define HL_QR_H

#include <Arduino.h>

// Draw the baked-in repository QR symbol, centred on the OLED.
// The whole panel is filled white so the symbol gets a quiet zone, and the
// modules are drawn black: standard polarity, which every scanner accepts.
void drawQrCode();

#endif