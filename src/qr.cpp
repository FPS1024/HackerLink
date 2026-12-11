#include "../include/app.h"

// ==========================================================
// QR symbol for the repository URL, baked into the firmware.
//
// There is no encoder in the build and nothing is fetched at runtime: the
// module pattern below was generated once, offline, for
//
//   https://github.com/FPS1024/HackerLink
//   QR version 3, error correction level L, mask 4, 29x29 modules
//
// Change the URL? Regenerate this table (any offline QR tool, 29x29, ECC L)
// and keep QR_SIZE in sync. Nothing else in the firmware has to change.
//
// Layout on the 128x64 panel: 29 modules at 2 px = 58 px, centred, with the
// panel filled white first so the symbol keeps a real quiet zone and the
// standard dark-on-light polarity every scanner expects.
// ==========================================================

static const int QR_SIZE = 29;

// One row per entry, 4 bytes per row, MSB first; bits 29..31 are unused.
static const uint8_t QR_MODULES[QR_SIZE][4] = {
  {0xFE, 0xE3, 0x8B, 0xF8},  // row 0
  {0x82, 0x3A, 0x32, 0x08},  // row 1
  {0xBA, 0x6A, 0x72, 0xE8},  // row 2
  {0xBA, 0xB8, 0x8A, 0xE8},  // row 3
  {0xBA, 0xE3, 0x92, 0xE8},  // row 4
  {0x82, 0x88, 0xBA, 0x08},  // row 5
  {0xFE, 0xAA, 0xAB, 0xF8},  // row 6
  {0x00, 0xC5, 0xC0, 0x00},  // row 7
  {0x8B, 0xB5, 0x77, 0xC8},  // row 8
  {0x39, 0xB7, 0x97, 0xF8},  // row 9
  {0x0E, 0x29, 0x83, 0x08},  // row 10
  {0x30, 0xA3, 0x5B, 0xD8},  // row 11
  {0x12, 0x5F, 0x7C, 0x10},  // row 12
  {0x1C, 0x60, 0x93, 0xF8},  // row 13
  {0x4A, 0x2F, 0xEF, 0x68},  // row 14
  {0x8D, 0x84, 0xDC, 0x18},  // row 15
  {0x1E, 0x3C, 0xE9, 0x10},  // row 16
  {0xB4, 0xFF, 0xEB, 0xD8},  // row 17
  {0x36, 0x29, 0x28, 0x28},  // row 18
  {0x2D, 0xE3, 0x6D, 0x98},  // row 19
  {0xDE, 0x4E, 0x0F, 0xC8},  // row 20
  {0x00, 0xD9, 0xF8, 0x88},  // row 21
  {0xFE, 0xA7, 0x5A, 0xE8},  // row 22
  {0x82, 0x74, 0xD8, 0x88},  // row 23
  {0xBA, 0x85, 0x5F, 0xD0},  // row 24
  {0xBA, 0x77, 0xA4, 0x08},  // row 25
  {0xBA, 0x37, 0x5C, 0x78},  // row 26
  {0x82, 0x30, 0xEE, 0xD8},  // row 27
  {0xFE, 0xFE, 0x4F, 0xD0},  // row 28
};

static const int QR_MARGIN_PX = 2;

void drawQrCode() {

  int scale = 1;

  while (
    QR_SIZE * (scale + 1) + 2 * QR_MARGIN_PX <= 64 &&
    QR_SIZE * (scale + 1) + 2 * QR_MARGIN_PX <= 128
  ) {
    scale++;
  }

  int px = (128 - QR_SIZE * scale) / 2;
  int py = (64 - QR_SIZE * scale) / 2;

  display.clearBuffer();

  // White sheet first: the empty border around the symbol is the quiet zone
  display.setDrawColor(1);
  display.drawBox(0, 0, 128, 64);

  // Dark modules on top (colour 0 = pixel off = black on the SSD1306)
  display.setDrawColor(0);

  for (int y = 0; y < QR_SIZE; y++) {
    for (int x = 0; x < QR_SIZE; x++) {

      if (QR_MODULES[y][x >> 3] & (0x80 >> (x & 7))) {
        display.drawBox(px + x * scale, py + y * scale, scale, scale);
      }
    }
  }

  // Restore the drawing colour: every other page draws text in colour 1,
  // leaving it at 0 here is what garbled the About screen on the way back.
  display.setDrawColor(1);

  display.sendBuffer();
}
