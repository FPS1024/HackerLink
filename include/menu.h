#ifndef HL_MENU_H
#define HL_MENU_H

#include <Arduino.h>
#include "types.h"

// ==========================================================
// Menu navigation layer.
//
// The menu only navigates. It knows nothing about radios: every wireless
// technology owns its own entry table (mod_*.h) and, once implemented, its own
// screens. Adding a new technology means adding one table and one line in
// menuTable(), not touching the pages that already work.
//
// There is deliberately no "Back" entry at the bottom of any menu: the BACK
// button walks up the tree (menuParent) and keeps every list short.
// ==========================================================

enum MenuId : uint8_t {
  MENU_MAIN = 0,
  MENU_WIRELESS,
  MENU_SUBGHZ,
  MENU_BT,
  MENU_WIFI,
  MENU_NFC,
  MENU_PLUGINS,
  MENU_COUNT
};

// Behaviour applied when an entry is activated
enum MenuFlags : uint8_t {
  MFLAG_NONE         = 0x00,
  MFLAG_MONITOR_ONLY = 0x01   // live view, never stores a record
};

struct MenuEntry {
  const char* label;
  Page        page;      // PAGE_NONE when the entry opens a submenu
  MenuId      submenu;   // MENU_COUNT when the entry opens a page
  uint8_t     flags;
  const char* appId;     // APP_PAGE entries: which app the loader should mount
};

const MenuEntry* menuTable(MenuId id, int& count);
const char*      menuTitle(MenuId id);
MenuId           menuParent(MenuId id);

void menuOpen(MenuId id);   // enter a menu, selection back to the top
void menuMove(int delta);   // UP / DOWN
void menuActivate();        // OK

// Mounts an app through the registry and switches to APP_PAGE. Returns false when
// the id is unknown or the ABI does not match, leaving the current page alone.
bool openApp(const char* appId);

#endif