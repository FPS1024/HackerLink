#include "../include/app.h"

#include <WiFi.h>

// ==========================================================
// Security audit.
//
// Everything here is derived from one scan, so the whole module is a pure
// function of apAt(0..apCount-1). It runs again whenever the scan generation
// changes, which keeps the audit and the scanner looking at the same snapshot.
// ==========================================================

static WifiAuditEntry entries[AP_MAX];
static int entryCount = 0;

static uint32_t seenGeneration = 0xFFFFFFFFUL;

// How strong an authentication mode is, only for the twin test: a BSSID that
// advertises the same SSID with a weaker mode than its neighbour is the
// suspicious one.
static int securityRank(uint8_t auth) {

  switch (auth) {

    case WIFI_AUTH_OPEN:            return 0;
    case WIFI_AUTH_WEP:             return 1;
    case WIFI_AUTH_WPA_PSK:         return 2;
    case WIFI_AUTH_WPA_WPA2_PSK:    return 3;
    case WIFI_AUTH_WPA2_PSK:        return 4;
    case WIFI_AUTH_OWE:             return 4;
    case WIFI_AUTH_WPA2_WPA3_PSK:   return 5;
    case WIFI_AUTH_WPA3_PSK:        return 6;
    case WIFI_AUTH_WPA2_ENTERPRISE: return 6;
    case WIFI_AUTH_WAPI_PSK:        return 4;
    default:                        return 4;
  }
}

static void refresh() {

  entryCount = 0;

  int count = apCount();

  for (int i = 0; i < count && entryCount < AP_MAX; i++) {

    const ApRecord* ap = apAt(i);

    if (ap == nullptr) {
      continue;
    }

    WifiAuditEntry& e = entries[entryCount++];

    e.apIndex = i;
    e.flags = 0;
    e.risk = AUDIT_RISK_NONE;

    if (ap->security == WIFI_AUTH_OPEN) {
      e.flags |= AUDIT_OPEN;
    }

    if (ap->security == WIFI_AUTH_WEP) {
      e.flags |= AUDIT_WEP;
    }

    if (ap->wps) {
      e.flags |= AUDIT_WPS;
    }

    if (ap->hidden) {
      e.flags |= AUDIT_HIDDEN;
    }
  }

  // Evil twin: same SSID, different BSSID, weaker security. A legitimate
  // repeater usually copies the security mode; a rogue one has no key, so it
  // has to advertise something weaker. Two BSSIDs with the same strength are
  // not flagged - that is a mesh, and crying wolf there would make the screen
  // useless in any hotel.
  for (int i = 0; i < entryCount; i++) {

    const ApRecord* a = apAt(entries[i].apIndex);

    if (a == nullptr || a->hidden) {
      continue;
    }

    for (int j = 0; j < entryCount; j++) {

      if (i == j) {
        continue;
      }

      const ApRecord* b = apAt(entries[j].apIndex);

      if (b == nullptr || b->hidden) {
        continue;
      }

      if (memcmp(a->bssid, b->bssid, 6) == 0) {
        continue;
      }

      if (strcmp(a->ssid, b->ssid) != 0) {
        continue;
      }

      if (securityRank(a->security) < securityRank(b->security)) {

        entries[i].flags |= AUDIT_TWIN;
        break;
      }
    }
  }

  // Risk: an open door is worse than a key under the mat, and a WPS button is
  // a key under the mat. The twin flag outranks WPS because a copy of a
  // network is actively misleading, not merely weak.
  for (int i = 0; i < entryCount; i++) {

    uint16_t f = entries[i].flags;

    if (f & (AUDIT_OPEN | AUDIT_WEP | AUDIT_TWIN)) {
      entries[i].risk = AUDIT_RISK_HIGH;
    }

    else if (f & AUDIT_WPS) {
      entries[i].risk = AUDIT_RISK_MED;
    }

    else if (f & AUDIT_HIDDEN) {
      entries[i].risk = AUDIT_RISK_LOW;
    }
  }

  // Highest risk first, then strongest signal. The insertion sort is fine for
  // 24 access points and keeps the order stable between refreshes.
  for (int i = 1; i < entryCount; i++) {

    WifiAuditEntry item = entries[i];

    const ApRecord* ia = apAt(item.apIndex);

    int j = i - 1;

    while (j >= 0) {

      const ApRecord* ja = apAt(entries[j].apIndex);

      bool after = entries[j].risk < item.risk;

      if (entries[j].risk == item.risk && ia != nullptr && ja != nullptr) {
        after = ja->rssi < ia->rssi;
      }

      if (!after) {
        break;
      }

      entries[j + 1] = entries[j];
      j--;
    }

    entries[j + 1] = item;
  }
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void wifiAuditEnter() {

  wifiScanEnter();

  // The scan engine keeps results across screens, but the radio may have been
  // switched off by another Wi-Fi app. Entering the audit is a request for a
  // current picture, so if no sweep is running, start one rather than grading
  // a list from an earlier visit.
  if (!wifiScanRunning()) {
    wifiScanRestart();
  }

  seenGeneration = 0xFFFFFFFFUL;

  wifiAuditPoll();
}

void wifiAuditLeave() {

  wifiScanLeave();
}

void wifiAuditPoll() {

  uint32_t gen = wifiScanGeneration();

  if (gen == seenGeneration) {
    return;
  }

  seenGeneration = gen;

  refresh();
}

int wifiAuditCount() {
  return entryCount;
}

const WifiAuditEntry* wifiAuditAt(int i) {

  if (i < 0 || i >= entryCount) {
    return nullptr;
  }

  return &entries[i];
}

const char* wifiAuditRiskText(uint8_t risk) {

  switch (risk) {

    case AUDIT_RISK_HIGH: return "HIGH";
    case AUDIT_RISK_MED:  return "MED";
    case AUDIT_RISK_LOW:  return "LOW";
    default:              return "-";
  }
}

void wifiAuditFlagsText(uint16_t flags, char* out, int len) {

  if (out == nullptr || len <= 0) {
    return;
  }

  out[0] = 0;

  struct FlagName {
    uint16_t flag;
    const char* name;
  };

  static const FlagName NAMES[] = {
    { AUDIT_OPEN,   "OPEN" },
    { AUDIT_WEP,    "WEP" },
    { AUDIT_WPS,    "WPS" },
    { AUDIT_HIDDEN, "HIDDEN" },
    { AUDIT_TWIN,   "TWIN?" }
  };

  for (unsigned i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {

    if ((flags & NAMES[i].flag) == 0) {
      continue;
    }

    if (out[0] != 0) {
      strncat(out, " ", len - strlen(out) - 1);
    }

    strncat(out, NAMES[i].name, len - strlen(out) - 1);
  }

  if (out[0] == 0) {
    strncpy(out, "NONE", len - 1);
    out[len - 1] = 0;
  }
}
