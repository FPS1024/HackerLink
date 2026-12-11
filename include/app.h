#ifndef HL_APP_H
#define HL_APP_H

// Single include for every translation unit.
// Order matters: constants -> types -> state -> module declarations.
//
// Required third-party libraries (full list and install notes at the top of
// config.h): U8g2 for the SSD1306 OLED, SmartRC-CC1101-Driver-Lib for the
// CC1101, plus ESP32 board support 3.3.12.
#include "config.h"
#include "types.h"
#include "menu.h"
#include "state.h"

#include "util.h"
#include "sysinfo.h"
#include "mod_subghz.h"
#include "mod_ble.h"
#include "mod_wifi.h"
#include "wifi_scan.h"
#include "ap_info.h"
#include "wifi_ap.h"
#include "ota.h"
#include "mod_nfc.h"
#include "qr.h"
#include "radio.h"
#include "ook.h"
#include "storage.h"
#include "ui.h"

#endif