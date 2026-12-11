#include "../include/app.h"

// ==========================================================
// Wi-Fi (802.11 scanner to be wired in later)
//
// Menu skeleton only, same placeholder screen as Bluetooth. The ESP32 radio
// can already scan, so Network Scanner is the first entry to implement.
// ==========================================================

const MenuEntry WIFI_ENTRIES[] = {
  { "Network Scanner",  PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Access Point Info", PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Channel Monitor",  PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Wi-Fi Analyzer",   PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
};

const int WIFI_COUNT =
  (int)(sizeof(WIFI_ENTRIES) / sizeof(WIFI_ENTRIES[0]));