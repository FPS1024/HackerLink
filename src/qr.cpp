#include "../include/app.h"

// Arduino.h defines LOW and HIGH as 0x0 / 0x1, which collide with
// QrCode::Ecc::LOW (and HIGH). Drop the two macros before pulling the encoder
// in: nothing in this file touches a button, so they are not needed here. The
// alternative - editing the vendored library - would make future updates of it
// harder for no gain.
#undef LOW
#undef HIGH

#include "qrcodegen.hpp"

// ==========================================================
// QR rendering with qrcodegen, encoded on the device.
//
// No network service, no pre-rendered table: the string is encoded here, which
// is what lets the join QR carry a password that did not exist when this file
// was written.
//
// Layout on the 128x64 panel: integer module size, as large as fits, centred on
// a white sheet. The sheet is the quiet zone; the modules are drawn in colour 0
// (pixel off = black), the standard dark-on-light polarity.
//
// Error correction is MEDIUM. The join payload is about 35 bytes, which lands on
// version 3 (29x29 modules, 42 bytes at MEDIUM) and therefore still fits at
// 2 px per module - 58 px tall, which is what keeps it scannable on a 0.96"
// panel. A much longer string bumps the version and the symbol drops to 1 px,
// which is when it gets hard to read: keep SSID and password short.
// ==========================================================

void drawQrPayload(const char* text) {

  qrcodegen::QrCode qr =
    qrcodegen::QrCode::encodeText(text, qrcodegen::QrCode::Ecc::MEDIUM);

  int size = qr.getSize();

  if (size <= 0) {
    return;
  }

  // Largest integer scale that still fits, leaving a couple of pixels of sheet
  // on every side.
  int scale = 1;

  while (size * (scale + 1) <= 124 && size * (scale + 1) <= 60) {
    scale++;
  }

  int px = (128 - size * scale) / 2;
  int py = (64 - size * scale) / 2;

  display.clearBuffer();

  display.setDrawColor(1);
  display.drawBox(0, 0, 128, 64);

  display.setDrawColor(0);

  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {

      if (qr.getModule(x, y)) {
        display.drawBox(px + x * scale, py + y * scale, scale, scale);
      }
    }
  }

  // Restore the drawing colour: every other page draws text in colour 1,
  // leaving it at 0 here is what once garbled the About screen on the way back.
  display.setDrawColor(1);

  display.sendBuffer();
}