#ifndef HL_WIFI_AUDIT_H
#define HL_WIFI_AUDIT_H

#include <Arduino.h>

#include "wifi_scan.h"

// ==========================================================
// Security audit: the scan results, graded.
//
// The Network Scanner answers "what is around". This view answers "which of
// it is worth worrying about": an open or WEP network, an access point that
// still offers WPS, a hidden SSID, and the interesting one - a second BSSID
// carrying the same SSID with weaker security, which is what an evil twin
// looks like from the outside.
//
// It rides the same sweep as the scanner: there is no second radio, and an
// audit that scans on its own schedule would only make both screens slower.
// ==========================================================

enum {
  AUDIT_OPEN   = 0x0001,
  AUDIT_WEP    = 0x0002,
  AUDIT_WPS    = 0x0004,
  AUDIT_HIDDEN = 0x0008,
  AUDIT_TWIN   = 0x0010
};

enum {
  AUDIT_RISK_NONE = 0,
  AUDIT_RISK_LOW = 1,
  AUDIT_RISK_MED = 2,
  AUDIT_RISK_HIGH = 3
};

struct WifiAuditEntry {
  int      apIndex;   // index into apAt()
  uint16_t flags;     // AUDIT_*
  uint8_t  risk;      // AUDIT_RISK_*
};

void wifiAuditEnter();
void wifiAuditLeave();
void wifiAuditPoll();            // call from loop()

int  wifiAuditCount();
const WifiAuditEntry* wifiAuditAt(int i);   // highest risk first

const char* wifiAuditRiskText(uint8_t risk);
void wifiAuditFlagsText(uint16_t flags, char* out, int len);

#endif
