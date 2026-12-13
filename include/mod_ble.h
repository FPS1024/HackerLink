#ifndef HL_MOD_BLE_H
#define HL_MOD_BLE_H

#include "../include/menu.h"

// Bluetooth module entry table. Every row names a registered app; builds with
// HL_ENABLE_BT=0 keep the same rows but point them at the shared placeholder,
// because there is no Bluetooth stack behind them.
extern const MenuEntry BT_ENTRIES[];
extern const int       BT_COUNT;

#endif
