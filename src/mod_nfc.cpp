#include "../include/app.h"

// ==========================================================
// NFC / RFID (needs a PN532 or similar module on I2C or SPI)
//
// No hardware support on the HL-32 V1 board yet, so the whole module is a menu
// skeleton on the placeholder screen. Emulation in particular will need a
// dedicated front end, not just the ESP32.
// ==========================================================

const MenuEntry NFC_ENTRIES[] = {
  { "Tag Scanner",     PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Tag Information", PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Tag Emulator",    PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Saved Tags",      PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
};

const int NFC_COUNT =
  (int)(sizeof(NFC_ENTRIES) / sizeof(NFC_ENTRIES[0]));