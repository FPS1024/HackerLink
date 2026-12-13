#ifndef HL_BLE_SCAN_H
#define HL_BLE_SCAN_H

#include <Arduino.h>

// ==========================================================
// BLE scanner, device table and advertisement parser.
//
// One scan engine serves every BLE screen from the live list and the device
// detail to the explorer, beacon lab and Apple Nearby. Keeping the table here
// means a device found on one page is still there on the next, and only one
// scan ever runs.
//
// Scanning is receive only. The stack is started, told to scan, and stopped
// again when the last BLE page is left, because the radio is shared with Wi-Fi
// and with sub-GHz capture. GATT Explorer is a separate client and stops this
// scan before it connects.
// ==========================================================

const int BLE_MAX  = 16;   // devices kept in the table
const int BLE_HIST = 60;   // RSSI samples kept for the pinned device
const int BLE_NAME = 20;
const int BLE_RAW_MAX = 62; // advertisement + scan response, as Bluedroid merges them

// A device is "visible" while its last advertisement is younger than this
const unsigned long BLE_VISIBLE_MS = 15000;

enum BleBeacon : uint8_t {
  BLE_BC_NONE = 0,
  BLE_BC_IBEACON,       // Apple 0x004C, type 0x02, length 0x15
  BLE_BC_EDDY_URL,      // Eddystone-URL, the one that carries a web address
  BLE_BC_EDDY_UID,
  BLE_BC_EDDY_TLM,
  BLE_BC_ALTBEACON
};

// Apple Continuity: the 0x004C manufacturer data that carries the "nearby
// device" advertisements behind Handoff, AirDrop, AirPods and Find My. This is
// receive-only classification; the board never emits one.
enum BleContinuity : uint8_t {
  BLE_CT_NONE = 0,
  BLE_CT_AIRDROP,       // 0x05
  BLE_CT_AIRPODS,       // 0x07
  BLE_CT_APPLETV,       // 0x09
  BLE_CT_HANDOFF,       // 0x0C
  BLE_CT_HOTSPOT,       // 0x0D / 0x0E
  BLE_CT_NEARBY,        // 0x0F / 0x10
  BLE_CT_FINDMY         // 0x12
};

struct BleDevice {
  uint8_t  addr[6];
  uint8_t  addrType;      // 0 public, 1 random (static / resolvable)
  uint8_t  advType;       // 0..4, ADV_IND .. SCAN_RSP
  bool     connectable;
  int8_t   rssi;
  int8_t   txPower;
  bool     hasTx;
  uint8_t  svcCount;
  bool     hasMfg;
  uint8_t  mfgOui[2];
  uint8_t  flags;         // AD type 0x01, LE limited / general discoverable

  uint8_t  beacon;
  uint8_t  continuity;    // BleContinuity, Apple 0x004C advertisement subtype
  uint8_t  uuid[16];      // iBeacon proximity UUID
  uint16_t major;
  uint16_t minor;
  char     url[24];       // Eddystone-URL, decoded

  char     name[BLE_NAME];
  uint32_t seen;
  uint32_t lastSeen;

  // The raw AD payload, advertisement and scan response concatenated by the
  // BLE stack. The parsed fields above are what the list and beacon views
  // show; this is the escape hatch for anything the parser does not decode,
  // and what the hex page dumps.
  uint8_t  raw[BLE_RAW_MAX];
  uint8_t  rawLen;
};

// Start the Bluedroid stack once; shared with the classic inquiry module.
void bleInitStack();

void bleScanEnter();
void bleScanLeave();
void bleScanPoll();        // call from loop()
void bleScanRestart();     // drop the table and scan again

bool bleScanRunning();     // true while the scan task owns the BT controller

int              bleKnownCount();
const BleDevice* bleKnownAt(int i);      // by advertisement count

int              bleVisibleCount();
const BleDevice* bleVisibleAt(int i);    // by RSSI, strongest first

int              bleBeaconCount();
const BleDevice* bleBeaconAt(int i);     // beacons only

// Apple Continuity advertisers, strongest first. Only devices currently
// visible: a stale AirPods entry from ten minutes ago is not "nearby".
int              bleContinuityCount();
const BleDevice* bleContinuityAt(int i);

// Look one up by address, e.g. after the list cursor moved on
const BleDevice* bleByAddr(const uint8_t* addr);

// Follow one device: the signal page graphs its RSSI over time
void             blePin(const BleDevice* device);
const BleDevice* blePinned();
bool             blePinAlive();          // still being heard

int              bleHistLen();
int8_t           bleHistAt(int i);       // oldest first

const char*      bleBeaconText(uint8_t kind);
const char*      bleContinuityText(uint8_t kind);
const char*      bleAdvTypeText(uint8_t advType);

#endif