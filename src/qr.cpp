#include "../include/app.h"

// Arduino.h defines LOW and HIGH as macros, which collide with the members of
// qrcodegen::QrCode::Ecc that carry the same names. Hide the macros while the
// library header is parsed and take a copy of the level we need.
#pragma push_macro("LOW")
#pragma push_macro("HIGH")
#undef LOW
#undef HIGH
#include "qrcodegen.hpp"
static const qrcodegen::QrCode::Ecc QR_ECC = qrcodegen::QrCode::Ecc::LOW;
#pragma pop_macro("HIGH")
#pragma pop_macro("LOW")

// ==========================================================
// QR code rendering for the About screen.
// Encoding is done by the vendored qrcodegen library (MIT, Project Nayuki):
// src/qrcodegen.hpp (kept next to its .cpp so the plain include below finds it),
// src/qrcodegen.cpp, LICENSE-qrcodegen.txt.
//
// Layout on a 128x64 panel:
//   a full repo URL needs version 3 (29 modules) at ECC LOW;
//   29 * 2 = 58 px fits the 64 px height, leaves a small quiet zone above and
//   below and plenty of room left and right.
//   The panel is filled white first so the border around the symbol is a real
//   white quiet zone, then the dark modules are drawn on top.
// ==========================================================

static const int QR_MARGIN_PX = 2;

static qrcodegen::QrCode* qrCode = nullptr;
static int qrScale = 1;

void drawQrCode(const char* text) {

  // Encoding is the expensive part, so it runs once per page entry;
  // gotoPage() clears qrDrawn to force a rebuild when the page is opened.
  if (!qrDrawn) {

    delete qrCode;
    qrCode = nullptr;

    qrCode = new qrcodegen::QrCode(
      qrcodegen::QrCode::encodeText(text, QR_ECC)
    );

    int size = qrCode->getSize();

    qrScale = 1;

    while (
      size * (qrScale + 1) + 2 * QR_MARGIN_PX <= 64 &&
      size * (qrScale + 1) + 2 * QR_MARGIN_PX <= 128
    ) {
      qrScale++;
    }

    qrDrawn = true;
  }

  int size = qrCode->getSize();

  int px = (128 - size * qrScale) / 2;
  int py = (64 - size * qrScale) / 2;

  display.clearBuffer();

  // White sheet first: the empty border around the symbol is the quiet zone
  display.setDrawColor(1);
  display.drawBox(0, 0, 128, 64);

  // Dark modules on top (colour 0 = pixel off = black on the SSD1306)
  display.setDrawColor(0);

  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {

      if (qrCode->getModule(x, y)) {
        display.drawBox(px + x * qrScale, py + y * qrScale, qrScale, qrScale);
      }
    }
  }

  display.sendBuffer();
}