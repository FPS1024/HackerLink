#include "../include/app.h"

// ==========================================================
// Bluetooth: two radios, seven screens.
//
// BLE Scanner, Device Explorer, Beacon Lab, Apple Nearby and Signal Monitor
// all read the same scan table (ble_scan.cpp) - start on one of them and the
// devices are already there on the next. Classic Scanner is the other radio: a
// BR/EDR inquiry through the Bluedroid GAP layer (bt_classic.cpp), which sees
// the headsets, keyboards and car kits that never advertise over BLE.
//
// GATT Explorer is the exception to the receive-only rule: it opens one short
// connection on request, enumerates services, and disconnects before resuming
// the scan. Nothing is advertised or paired, and nothing is read or written.
// ==========================================================

#if HL_ENABLE_BT

const MenuEntry BT_ENTRIES[] = {
  { "BLE Scanner",      APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.blescan" },
  { "Classic Scanner",  APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.classic" },
  { "Device Explorer",  APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.explorer" },
  { "Beacon Lab",       APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.beacon" },
  { "Apple Nearby",     APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.apple" },
  { "Apple Sim",        APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.applesim" },
  { "Signal Monitor",   APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.signal" },
  { "GATT Explorer",    APP_PAGE, MENU_COUNT, MFLAG_NONE, "bt.gatt" },
};

#else

// Built without Bluetooth: same five rows, so the menu looks the same, but they
// open the shared placeholder instead of a page that has no radio behind it.
const MenuEntry BT_ENTRIES[] = {
  { "BLE Scanner",      PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Classic Scanner",  PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Device Explorer",  PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Beacon Lab",       PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Apple Nearby",     PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Apple Sim",        PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Signal Monitor",   PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "GATT Explorer",    PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
};

#endif

const int BT_COUNT =
  (int)(sizeof(BT_ENTRIES) / sizeof(BT_ENTRIES[0]));