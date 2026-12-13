#include "../include/app.h"

// ==========================================================
// Wi-Fi (802.11, 2.4 GHz)
//
// Network Scanner is the list of access points, including the per-AP detail
// and the raw beacon view, so there is no separate "Access Point Info" entry
// to duplicate it. "Access Point" is the other direction: this board as an
// access point, so a phone can join it (credentials and join QR in wifi_ap.cpp).
// Channel Monitor and Wi-Fi Analyzer are the two views of the band itself:
// counts per channel, and those counts over time.
// Radio code lives in the modules, so the menu layer stays free of it.
// ==========================================================

const MenuEntry WIFI_ENTRIES[] = {
  { "Network Scanner",  APP_PAGE, MENU_COUNT, MFLAG_NONE, "wifi.scan" },
  { "Security Audit",   APP_PAGE, MENU_COUNT, MFLAG_NONE, "wifi.audit" },
  { "Client Radar",     APP_PAGE, MENU_COUNT, MFLAG_NONE, "wifi.probe" },
  { "Intrusion Watch",  APP_PAGE, MENU_COUNT, MFLAG_NONE, "wifi.watch" },
  { "Access Point",     APP_PAGE, MENU_COUNT, MFLAG_NONE, "wifi.ap" },
  { "Channel Monitor",  APP_PAGE, MENU_COUNT, MFLAG_NONE, "wifi.chanmon" },
  { "Wi-Fi Analyzer",   APP_PAGE, MENU_COUNT, MFLAG_NONE, "wifi.analyzer" },
};

const int WIFI_COUNT =
  (int)(sizeof(WIFI_ENTRIES) / sizeof(WIFI_ENTRIES[0]));