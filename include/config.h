#ifndef HL_CONFIG_H
#define HL_CONFIG_H

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <U8g2lib.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <Preferences.h>

// ==========================================================
// HACKERLINK HL-32 V1
// ESP32 + SSD1306 (I2C) + CC1101 (SPI)
//
// ----------------------------------------------------------
// THIRD-PARTY LIBRARIES - INSTALL THESE BEFORE COMPILING
// (Arduino IDE: Tools > Manage Libraries..., search by name)
//
//   1. U8g2                         version 2.36.19 or newer
//      by oliver / olikraus
//      https://github.com/olikraus/u8g2
//      Drives the SSD1306 128x64 OLED (I2C, hardware driver with
//      frame buffer, "F_HW_I2C" variant used below).
//
//   2. SmartRC-CC1101-Driver-Lib    version 3.0.2 or newer
//      by Little Satan (LSatan)
//      https://github.com/LSatan/SmartRC-CC1101-Driver-Lib
//      Drives the CC1101 transceiver over SPI. Provides the global
//      object ELECHOUSE_cc1101 and the forwarded header
//      ELECHOUSE_CC1101_SRC_DRV.h used in the include list below.
//
//   3. ESP32 board support (core)   version 3.3.12
//      by Espressif Systems
//      Board manager URL:
//      https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
//      Select "ESP32 Dev Module".
//
// Do NOT install the "Preferences" library from the Library Manager.
// The ESP32 core already ships one at
//   <core>/libraries/Preferences
// and the third-party version fails with #error on ESP32. If both are
// present the IDE may pick the wrong one; delete the extra copy and
// keep only the one inside the ESP32 core.
//
// Everything else used here (Arduino.h, Wire, SPI) comes with the core.
// ----------------------------------------------------------
//
// Module layout:
//   include/config.h    constants, pins, tables, display object
//   include/types.h     enums and structs
//   include/state.h     mutable global state (C++17 inline variables)
//   src/radio.cpp       band handling, chip init, packet TX/RX
//   src/ook.cpp         OOK edge capture, burst record, verbatim replay
//   src/storage.cpp     NVS persistence, record add/delete
//   src/ui.cpp          OLED drawing, button scanning, page logic
//   src/wifi_scan.cpp   Wi-Fi scanner (async sweep, sorted by RSSI)
//   src/ap_info.cpp     raw beacon parser (ciphers, PMF, HT, vendor IEs)
//   src/wifi_ap.cpp     access point mode (per-board credentials, join QR)
//   src/qr.cpp          QR rendering on top of the vendored qrcodegen
//   src/ota.cpp         firmware upload endpoint (Update.h + WebServer)
//   src/sysinfo.cpp     flash geometry, read once at boot
//   src/util.cpp        serial helpers
//   HackerLink.ino      setup() / loop() only
//
// This file holds no mutable state, only constants and the display object.
// ==========================================================

#define FW_VERSION "3.0.0"

// System Info is paged; add a page by extending the switch in drawSystemInfo()
#define SYSINFO_PAGES 4
#define HW_MODEL   "HL-32 V1"

// ---- OLED (I2C) ----
#define OLED_SCL 16
#define OLED_SDA 17

inline U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(
  U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA
);

// ---- Buttons (active low, internal pull-up) ----
#define KEY_UP    23
#define KEY_DOWN  22
#define KEY_BACK  19
#define KEY_OK    18

// Key indices passed to handleButton()
inline const int buttonPins[4] = {
  KEY_UP, KEY_DOWN, KEY_BACK, KEY_OK
};

inline const unsigned long DEBOUNCE_MS   = 35;
inline const unsigned long LONG_PRESS_MS = 1000;

// ---- CC1101 (SPI) ----
#define CC1101_GDO0 27
#define CC1101_CSN  25
#define CC1101_SCK  14
#define CC1101_MISO 26
#define CC1101_MOSI 13

// ---- Band presets ----
// The CC1101 only covers 300-348 / 387-464 / 779-928 MHz. Crossing a band
// boundary requires a full Init(), otherwise the front end and the PA table
// stay configured for the old band.
inline const float bandFreqs[4] = {315.00f, 433.42f, 433.92f, 868.35f};
inline const char* const bandNames[4] = {"315.00", "433.42", "433.92", "868.35"};
inline const int     BAND_COUNT   = 4;
inline const uint8_t BAND_DEFAULT = 2;   // 433.92 MHz

// ---- Record labels ----
// Preset names only: with four buttons there is no room for text input.
inline const char* const labelNames[8] = {
  "NONE", "GARAGE", "E-BIKE", "BELL", "GATE", "CAR", "HOME", "OTHER"
};
inline const int LABEL_COUNT = 8;

// ---- Radio, packet (2-FSK) mode ----
inline const float RADIO_FREQ     = 433.92;   // MHz, default for packet mode
inline const float RADIO_DRATE    = 4.8;      // kBaud
inline const float RADIO_RXBW     = 101.0;    // kHz
inline const float RADIO_DEV      = 20.0;     // kHz
inline const int   RADIO_TX_POWER = 10;       // dBm
inline const uint8_t SYNC_HI = 0xD3;
inline const uint8_t SYNC_LO = 0x91;

// ---- Radio, OOK raw mode ----
inline const float RADIO_RXBW_OOK = 203.0;    // kHz

// ---- Raw capture ----
inline const int RAW_RING  = 512;   // edge ring buffer (written by the ISR)
inline const int MAX_EDGES = 400;   // max edges per record (about 8 frames)
inline const int MAX_FRAMES = 8;

inline const uint16_t BURST_GAP_US = 35000;  // silence longer than this ends a burst
inline const uint16_t SYNC_MIN_US  = 3500;   // a low at least this long is a sync header

// ---- Auto scan ----
// Move to the next band after a quiet period and lock it as soon as an edge
// arrives, otherwise a single frame would be split in half.
inline const unsigned long AUTO_HOP_MS   = 400;
inline const unsigned long AUTO_QUIET_MS = 250;
inline const unsigned long BAND_LOCK_MS  = 4000;

// ---- Noise watchdog (diagnostics) ----
// OOK has no carrier threshold, so GDO0 toggles randomly without a signal.
// Many edges without a single stored burst means the band is jammed.
inline const uint32_t NOISE_EDGE_LIMIT = 1500;

// ---- Packet RX ----
inline const int PKT_MAX = 32;

// ---- Energy detection (packet mode only) ----
inline const int ENERGY_THRESHOLD_DBM  = -85;
inline const int RELEASE_THRESHOLD_DBM = -92;
inline const int CONFIRM_SAMPLES       = 2;
inline const unsigned long REARM_TIME_MS = 1200;

// ---- Storage ----
inline const int CAPTURE_SIZE = 20;
inline const int PAYLOAD_KEEP = 6;

// ---- Access point mode ----
// The board can raise its own 2.4 GHz network so a phone or laptop can join it.
// Credentials are generated on first boot and stored in NVS, never compiled in:
// a public repository therefore contains no usable default password.
inline const uint8_t  AP_CHANNEL           = 6;
inline const uint8_t  AP_MAX_CLIENTS       = 4;
inline const int      AP_PASS_LEN          = 8;
// No client joined for this long and the access point shuts itself down, so it
// does not keep broadcasting the device name while the board is in a pocket.
inline const unsigned long AP_IDLE_TIMEOUT_MS = 300000UL;   // 5 minutes

// ---- OTA update ----
// The access point listens on this port; the upload goes to /update, so the
// command is "curl -F 'firmware=@build.bin' http://192.168.4.1:8080/update".
inline const uint16_t OTA_PORT = 8080;
// Bytes the multipart envelope adds to Content-Length; only used so the progress
// bar does not stall a percent short of the end.
inline const unsigned long OTA_ENVELOPE_BYTES = 256;

// ---- Bluetooth ----
// Bluedroid (BLE + classic) adds roughly 730 KB of flash. That does not fit the
// 1.9 MB app slot of the 4 MB partition table - it lands at 102% - so the 16 MB
// profile is what the Bluetooth screens are built for. Set this to 0 on a 4 MB
// board to compile them out; the Bluetooth menu then falls back to placeholder
// screens and the firmware stays around 1.3 MB.
//
// Guarded so build.sh can override it: arduino-cli --build-property
// "build.extra_flags=-DHL_ENABLE_BT=0" wins over the default below.
// About screen: lines of the notice visible at once, and how far one key press
// scrolls. 5 lines fit under the header at 5x7.
#define NOTICE_ROWS 5
#define NOTICE_STEP 4

// App loader diagnostics: prints the ABI table at boot and reports the first app
// that overruns its loop budget over Serial. Costs a few hundred bytes, so it is
// on in development builds and can be switched off with -DHL_APP_DIAG=0.
#ifndef HL_APP_DIAG
#define HL_APP_DIAG 1
#endif

#ifndef HL_ENABLE_BT
#define HL_ENABLE_BT 1
#endif

// ---- Radio activity LEDs ----
// One LED per radio, lit while that front end is actually in use (the same
// rule the PSP uses for the Memory Stick light). Set a pin to -1 for "not
// fitted"; the default build fits none, so this costs nothing until wired.
//
// The ids match hl_radio_id_t: 1 Wi-Fi, 2 Bluetooth, 3 Sub-GHz, 4 IR, 5 NFC.
#ifndef HL_ENABLE_LED
#define HL_ENABLE_LED 1
#endif

#define LED_ACTIVE_HIGH 1

#define LED_PIN_WIFI    -1
#define LED_PIN_BT      -1
#define LED_PIN_SUBGHZ  -1
#define LED_PIN_IR      -1
#define LED_PIN_NFC     -1

// ---- Declarative plugins ----
// Plugins live on the FATFS partition and are only built into the 16 MB
// profile (the 4 MB table has no FATFS partition). build.sh 4m passes
// -DHL_ENABLE_PLUGINS=0.
#ifndef HL_ENABLE_PLUGINS
#define HL_ENABLE_PLUGINS 1
#endif

inline const uint16_t PLUGIN_PORT = 8081;

// ---- Presentation backend selection ----
// 1 = the stock U8g2 renderer for the 128x64 monochrome panel (src/hl_ui_stock.cpp).
// To ship a different look, or a different panel, add src/hl_ui_<name>.cpp that
// defines hlUiBackend(), and build with -DHL_UI_BACKEND_STOCK=0 so the stock
// file is left out. See include/hl_ui.h for the contract.
#ifndef HL_UI_BACKEND_STOCK
#define HL_UI_BACKEND_STOCK 1
#endif

// ---- Repository URL, shown on the About screen ----
// REPO_SLUG is what the About screen prints; REPO_URL is the full address for
// the documentation. Neither is drawn as a QR symbol any more - the join QR of
// access point mode took that job over, and it is the one that actually has to
// be scanned.
#define REPO_SLUG "FPS1024/HackerLink"
#define REPO_URL  "https://github.com/" REPO_SLUG

// ---- Timing ----
inline const unsigned long SAMPLE_INTERVAL = 250;
inline const unsigned long DRAW_INTERVAL   = 150;

#endif