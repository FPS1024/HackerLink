#include "../include/app.h"

// ==========================================================
// Menu tables and navigation.
//
// MENU_MAIN and MENU_WIRELESS live here; each wireless technology exports its
// own table (see mod_*.cpp). No "Back" entries: BACK walks up via menuParent().
// ==========================================================

static const MenuEntry MAIN_ENTRIES[] = {
  { "Wireless",       PAGE_NONE,           MENU_WIRELESS, MFLAG_NONE },
  { "Signal Monitor", APP_PAGE,            MENU_COUNT,    MFLAG_NONE, "subghz.monitor" },
  { "Device Manager", DEVICE_MANAGER_PAGE, MENU_COUNT,    MFLAG_NONE },
  { "System Info",    APP_PAGE,            MENU_COUNT,    MFLAG_NONE, "core.sysinfo" },
  { "About",          ABOUT_PAGE,          MENU_COUNT,    MFLAG_NONE },
};

static const MenuEntry WIRELESS_ENTRIES[] = {
  { "Sub-GHz",     PAGE_NONE, MENU_SUBGHZ, MFLAG_NONE },
  { "Bluetooth",   PAGE_NONE, MENU_BT,     MFLAG_NONE },
  { "Wi-Fi",       PAGE_NONE, MENU_WIFI,   MFLAG_NONE },
  { "NFC / RFID",  PAGE_NONE, MENU_NFC,    MFLAG_NONE },
};

const MenuEntry* menuTable(MenuId id, int& count) {

  switch (id) {

    case MENU_MAIN:
      count = (int)(sizeof(MAIN_ENTRIES) / sizeof(MAIN_ENTRIES[0]));
      return MAIN_ENTRIES;

    case MENU_WIRELESS:
      count = (int)(sizeof(WIRELESS_ENTRIES) / sizeof(WIRELESS_ENTRIES[0]));
      return WIRELESS_ENTRIES;

    case MENU_SUBGHZ:
      count = SUBGHZ_COUNT;
      return SUBGHZ_ENTRIES;

    case MENU_BT:
      count = BT_COUNT;
      return BT_ENTRIES;

    case MENU_WIFI:
      count = WIFI_COUNT;
      return WIFI_ENTRIES;

    case MENU_NFC:
      count = NFC_COUNT;
      return NFC_ENTRIES;

    default:
      break;
  }

  count = 0;
  return nullptr;
}

const char* menuTitle(MenuId id) {

  switch (id) {

    case MENU_MAIN:     return "HACKERLINK";
    case MENU_WIRELESS: return "WIRELESS";
    case MENU_SUBGHZ:   return "SUB-GHZ";
    case MENU_BT:       return "BLUETOOTH";
    case MENU_WIFI:     return "WI-FI";
    case MENU_NFC:      return "NFC / RFID";
    default:            return "";
  }
}

// MENU_COUNT means "no parent": BACK does nothing on the main menu
MenuId menuParent(MenuId id) {

  switch (id) {

    case MENU_WIRELESS:
    case MENU_SUBGHZ:
    case MENU_BT:
    case MENU_WIFI:
    case MENU_NFC:
      return (id == MENU_WIRELESS) ? MENU_MAIN : MENU_WIRELESS;

    default:
      return MENU_COUNT;
  }
}

void menuOpen(MenuId id) {

  if (currentMenu != id) {

    // Remember where the cursor was in the level we are leaving, and restore the
    // one we are entering, so UP/DOWN through a submenu is not a walk from zero.
    menuSavedIndex[currentMenu] = menuIndex;
    menuSavedTop[currentMenu] = menuTop;

    menuIndex = menuSavedIndex[id];
    menuTop = menuSavedTop[id];

    int count = 0;

    if (menuTable(id, count) == nullptr || count <= 0) {
      menuIndex = 0;
      menuTop = 0;
    }

    else if (menuIndex >= count) {
      menuIndex = count - 1;
    }
  }

  currentMenu = id;

  gotoPage(MENU_PAGE);
}

void menuMove(int delta) {

  int count = 0;

  const MenuEntry* entries = menuTable(currentMenu, count);

  if (entries == nullptr || count <= 0) {
    return;
  }

  menuIndex += delta;

  if (menuIndex < 0) {
    menuIndex = count - 1;
  }

  if (menuIndex >= count) {
    menuIndex = 0;
  }
}

void menuActivate() {

  int count = 0;

  const MenuEntry* entries = menuTable(currentMenu, count);

  if (entries == nullptr || menuIndex < 0 || menuIndex >= count) {
    return;
  }

  const MenuEntry& entry = entries[menuIndex];

  // Registered apps: the table names an id, the loader owns everything else -
  // radio arbitration, lifecycle and the page they run on.
  if (entry.appId != nullptr) {
    openApp(entry.appId);
    return;
  }

  if (entry.submenu != MENU_COUNT) {
    menuOpen(entry.submenu);
    return;
  }

  // Entries that are not wired yet share one placeholder screen; it takes the
  // label straight from the table, so a new stub needs no extra code.
  if (entry.page == PLACEHOLDER_PAGE) {
    placeholderLabel = entry.label;
  }

  // Monitor mode: live view, but no burst ever lands in a record slot
  if (entry.page == OOK_RX_PAGE) {
    captureEnabled = ((entry.flags & MFLAG_MONITOR_ONLY) == 0);
  }

  gotoPage(entry.page);
}