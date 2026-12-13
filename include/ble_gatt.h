#ifndef HL_BLE_GATT_H
#define HL_BLE_GATT_H

#include <Arduino.h>

#include "ble_scan.h"

// ==========================================================
// GATT explorer.
//
// Unlike every other Bluetooth screen, this one connects: a service and
// characteristic list only exists inside a connection, so an advertisement
// cannot show it. The connection is opened on request, used to enumerate, and
// closed again immediately - nothing is read, written or subscribed, and the
// scan resumes as soon as the snapshot is taken.
//
// The device list is the same scan table the other BLE screens populate, so
// entering here does not require a second sweep.
// ==========================================================

const int GATT_MAX_ITEMS = 48;

// What a characteristic can do. Kept as a bitmask because the panel has room
// for three letters, not six words.
enum {
  GATT_P_READ      = 0x01,
  GATT_P_WRITE_NR  = 0x02,
  GATT_P_WRITE     = 0x04,
  GATT_P_NOTIFY    = 0x08,
  GATT_P_INDICATE  = 0x10,
  GATT_P_BROADCAST = 0x20
};

struct GattItem {
  char    uuid[20];    // short display form: 0x2A37 or the first 8 hex digits
  uint8_t props;       // GATT_P_*
  bool    isService;   // service header row, or a characteristic under it
};

void gattEnter();
void gattLeave();
void gattPoll();             // call from loop()

int  gattDeviceCount();
const BleDevice* gattDeviceAt(int i);   // visible and connectable, strongest first

// Blocking: stops the scan, connects, enumerates, disconnects, resumes the
// scan. Returns true when the connection was established; the item list may
// still be empty when the peer exposes no services.
bool gattConnect(const uint8_t* addr, uint8_t addrType);

// True while the scan is stopped for a connection. The scan is what normally
// keeps the BT radio marked active, so this window has to be reported.
bool gattBusy();

int  gattItemCount();
const GattItem* gattItemAt(int i);

void gattClearItems();

// "R W N" style compact property string. Returns out.
const char* gattPropsText(uint8_t props, char* out, int len);

#endif
