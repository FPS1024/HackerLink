#ifndef HL_AP_INFO_H
#define HL_AP_INFO_H

#include <Arduino.h>

#include "wifi_scan.h"

// ==========================================================
// Access point inspector.
//
// The scanner only sees what WiFi.scanNetworks() hands over. Everything else —
// cipher suites, AKM list, the PMF flags, HT width, country, vendor IEs — lives
// in the raw beacon body, so this module puts the radio in promiscuous mode,
// waits for one beacon from one BSSID, and parses the information elements.
//
// One snapshot at a time: apInfoStart() arms the sniffer, apInfoPoll() closes it
// as soon as the frame arrives (or after the timeout), and the parsed result
// stays valid until the next start.
// ==========================================================

struct ApInfo {
  bool     valid;

  uint8_t  channel;
  int8_t   rssi;

  uint16_t beaconInterval;   // TU, 1 TU = 1024 us
  uint8_t  dtim;
  uint16_t capability;       // ESS / privacy / short slot ...

  // RSN element
  bool     hasRsn;
  uint8_t  groupCipher;
  uint8_t  pairwiseCipher;
  uint8_t  akm;              // first AKM suite
  uint8_t  akmExtra;         // second AKM suite, 0 when absent
  bool     mfpr;             // management frame protection required
  bool     mfpc;             // management frame protection capable

  // PHY
  bool     hasHt;
  bool     ht40;
  float    maxRate;          // Mbps, from the supported rates IEs
  char     country[3];
  bool     hasCountry;

  // Vendor specific elements
  uint8_t  vendorOui[3][3];
  int      vendorCount;
};

void            apInfoStart(const ApRecord* ap);
void            apInfoPoll();
void            apInfoStop();

bool            apInfoRunning();
bool            apInfoFailed();
const ApInfo&   apInfoData();

const char*     apCipherText(uint8_t type);
const char*     apAkmText(uint8_t type);
const char*     apSecurityText(const ApInfo& info);

#endif