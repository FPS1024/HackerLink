#ifndef HL_WIFI_SCAN_H
#define HL_WIFI_SCAN_H

#include <Arduino.h>

// ==========================================================
// Wi-Fi access point scanner.
//
// One async scan at a time: WiFi.scanNetworks(true, true) returns immediately
// and the results are collected by wifiScanPoll() from loop(), so the display
// keeps refreshing and the buttons stay responsive while the radio sweeps.
//
// The ESP32 shares one radio between Wi-Fi and Bluetooth, and its coexistence
// timers can disturb sub-GHz capture, so the Wi-Fi front end is switched off
// again when the scanner is left.
// ==========================================================

struct ApRecord {
  char     ssid[33];
  uint8_t  bssid[6];
  int8_t   rssi;
  uint8_t  channel;
  uint8_t  security;   // wifi_auth_mode_t
  bool     hidden;
};

const int AP_MAX = 24;

int             apCount();
const ApRecord* apAt(int index);

bool     wifiScanRunning();
bool     wifiScanFailed();
uint32_t wifiScanAgeMs();      // since the last completed scan

void wifiScanEnter();          // page entered: make sure the data is fresh
void wifiScanLeave();          // page left: radio off, buffers released
void wifiScanPoll();           // call from loop()
void wifiScanRestart();        // force a new sweep

// Short label for the security field, e.g. "WPA2" or "WPA2/WPA3"
const char* wifiSecText(uint8_t authMode);

#endif