#ifndef HL_BT_CLASSIC_H
#define HL_BT_CLASSIC_H

#include <Arduino.h>

// ==========================================================
// Classic Bluetooth inquiry (BR/EDR).
//
// The BLE scanner cannot see headsets, keyboards, car kits or phones that only
// speak classic, so this runs a real inquiry through the Bluedroid GAP layer.
// Nothing is paired or connected: the inquiry only collects what a device
// answers to "who is around" - address, name, class of device and RSSI.
//
// The controller runs in BTDM mode (classic and BLE share it), which is why
// this and the BLE scanner must never run at the same time: one page owns the
// radio, and gotoPage() stops the other.
// ==========================================================

const int BT_MAX = 12;

struct BtDevice {
  uint8_t  bda[6];
  char     name[20];
  int8_t   rssi;
  uint32_t cod;      // class of device, decoded by btClassText()
};

void btClassicEnter();
void btClassicLeave();
void btClassicPoll();          // call from loop()

bool     btClassicRunning();   // inquiry in progress
int      btClassicCount();
const BtDevice* btClassicAt(int i);   // strongest first

const char* btClassText(uint32_t cod);
const char* btAddrText(const uint8_t* bda, char* out);   // out needs 18 bytes

#endif