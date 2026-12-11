#include "../include/app.h"

// ==========================================================
// Bluetooth (BTstack / NimBLE to be wired in later)
//
// The menu skeleton is in place so the structure does not change when the code
// arrives: every entry currently opens the shared placeholder screen, which
// shows only the name of the module and a hint.
// ==========================================================

const MenuEntry BT_ENTRIES[] = {
  { "BLE Scanner",      PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Classic Scanner",  PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Device Explorer",  PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Beacon Lab",       PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
  { "Signal Monitor",   PLACEHOLDER_PAGE, MENU_COUNT, MFLAG_NONE },
};

const int BT_COUNT =
  (int)(sizeof(BT_ENTRIES) / sizeof(BT_ENTRIES[0]));