#ifndef HL_MOD_SUBGHZ_H
#define HL_MOD_SUBGHZ_H

#include "../include/menu.h"

// Sub-GHz module (CC1101, 300-348 / 387-464 / 779-928 MHz).
// Signal Monitor and Signal Capture share one screen; the MONITOR_ONLY flag
// keeps the first one from touching the saved record slots.
extern const MenuEntry SUBGHZ_ENTRIES[];
extern const int       SUBGHZ_COUNT;

#endif
