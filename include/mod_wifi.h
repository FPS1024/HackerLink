#ifndef HL_MOD_WIFI_H
#define HL_MOD_WIFI_H

#include "../include/menu.h"

// Wi-Fi module: entry table only. The screens live in wifi_scan.cpp (list and
// per-AP detail), ap_info.cpp (raw beacon), wifi_ap.cpp (this board as an
// access point), chan_mon.cpp and wifi_analyzer.cpp (the band itself).
extern const MenuEntry WIFI_ENTRIES[];
extern const int       WIFI_COUNT;

#endif
