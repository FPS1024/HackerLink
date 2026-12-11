#include "../include/app.h"

// ==========================================================
// Wi-Fi (802.11, 2.4 GHz)
//
// Network Scanner is live and includes the per-AP detail plus the raw beacon
// view, so there is no separate "Access Point Info" entry to duplicate it.
// "Access Point" is the other direction: this board as an access point, so a
// phone can join it (credentials and join QR in wifi_ap.cpp).
// The last two entries still open the shared placeholder screen. Radio code
// lives in the modules, so the menu layer stays free of it.
// ==========================================================

const MenuEntry WIFI_ENTRIES[] = {
  { "Network Scanner",  WIFI_SCAN_PAGE,   MENU_COUNT, MFLAG_NONE },
  { "Access Point",     WIFI_APMODE_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Channel Monitor",  PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Wi-Fi Analyzer",   PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
};

const int WIFI_COUNT =
  (int)(sizeof(WIFI_ENTRIES) / sizeof(WIFI_ENTRIES[0]));