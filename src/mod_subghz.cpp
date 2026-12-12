#include "../include/app.h"

// ==========================================================
// Sub-GHz (CC1101)
//
// Signal Monitor and Signal Capture open the same live screen; the flag is what
// differs. Monitor mode still counts edges and locks the band, it just drops the
// burst instead of writing it into a record slot (see scanRawBuffer in ook.cpp).
// ==========================================================

const MenuEntry SUBGHZ_ENTRIES[] = {
  { "Signal Monitor", APP_PAGE,        MENU_COUNT, MFLAG_MONITOR_ONLY, "subghz.monitor" },
  { "Signal Capture", OOK_RX_PAGE,     MENU_COUNT, MFLAG_NONE },
  { "Saved Signals",  OOK_LIST_PAGE,   MENU_COUNT, MFLAG_NONE },
  { "Transmit",       TRANSMIT_PAGE,   MENU_COUNT, MFLAG_NONE },
  { "Packet RX",      LISTENING_PAGE,  MENU_COUNT, MFLAG_NONE },
  { "TX Settings",    TX_SET_PAGE,     MENU_COUNT, MFLAG_NONE },
};

const int SUBGHZ_COUNT =
  (int)(sizeof(SUBGHZ_ENTRIES) / sizeof(SUBGHZ_ENTRIES[0]));