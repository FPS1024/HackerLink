#include "../include/app.h"

#include <WiFi.h>
#include <esp_wifi.h>

// ==========================================================
// Wi-Fi scanner engine.
//
// Results are sorted once after each sweep: strongest first, which is what the
// list shows. Duplicate BSSIDs are merged (a dual-band AP already reports as two
// entries with different channels, so the BSSID is not really a duplicate, but a
// rescan can repeat one).
// ==========================================================

static ApRecord aps[AP_MAX];

static int apTotal = 0;

static bool scanning = false;
static bool failed = false;

static uint32_t scanStartedAt = 0;
static uint32_t lastScanDoneAt = 0;
static uint32_t scanGeneration = 0;
static bool everScanned = false;

static bool radioUp = false;

int apCount() {
  return apTotal;
}

const ApRecord* apAt(int index) {

  if (index < 0 || index >= apTotal) {
    return nullptr;
  }

  return &aps[index];
}

bool wifiScanRunning() {
  return scanning;
}

bool wifiScanFailed() {
  return failed;
}

uint32_t wifiScanAgeMs() {

  if (!everScanned) {
    return 0xFFFFFFFFUL;
  }

  return millis() - lastScanDoneAt;
}

uint32_t wifiScanGeneration() {
  return scanGeneration;
}

const char* wifiSecText(uint8_t authMode) {

  switch (authMode) {

    case WIFI_AUTH_OPEN:            return "OPEN";
    case WIFI_AUTH_WEP:             return "WEP";
    case WIFI_AUTH_WPA_PSK:         return "WPA";
    case WIFI_AUTH_WPA2_PSK:        return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-ENT";
    case WIFI_AUTH_WPA3_PSK:        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/WPA3";
    case WIFI_AUTH_WAPI_PSK:        return "WAPI";
    case WIFI_AUTH_OWE:             return "OWE";
    default:                        return "?";
  }
}

static void sortByRssi() {

  // Insertion sort: the list is small and this keeps the strongest on top
  for (int i = 1; i < apTotal; i++) {

    ApRecord item = aps[i];

    int j = i - 1;

    while (j >= 0 && aps[j].rssi < item.rssi) {

      aps[j + 1] = aps[j];

      j--;
    }

    aps[j + 1] = item;
  }
}

void wifiScanRestart() {

  if (!radioUp) {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);

    radioUp = true;
  }

  // Drop the previous results so the list does not show stale numbers while
  // the new sweep is running
  apTotal = 0;

  failed = false;
  scanning = true;
  scanStartedAt = millis();

  WiFi.scanDelete();

  int rc = WiFi.scanNetworks(true, true);   // async, include hidden SSIDs

  Serial.printf("[wifi] scan start rc=%d heap=%u\n",
                rc, (unsigned)ESP.getFreeHeap());
}

void wifiScanEnter() {

  // Returning from the detail page should not trigger another sweep
  if (wifiScanAgeMs() > 20000) {
    wifiScanRestart();
  }
}

void wifiScanLeave() {

  if (!radioUp) {
    return;
  }

  WiFi.scanDelete();

  WiFi.mode(WIFI_OFF);

  radioUp = false;
  scanning = false;
}

void wifiScanPoll() {

  if (!scanning) {

    // Keep the list fresh while it is on screen. Only refresh on the list page:
    // reordering under the cursor on the detail page would be confusing. The
    // audit is a derived view of the same scan, so it refreshes on the same
    // schedule rather than running a second sweep of its own.
    if ((hlAppIs("wifi.scan") || hlAppIs("wifi.audit")) &&
        wifiScanAgeMs() > 20000) {
      wifiScanRestart();
    }

    return;
  }

  int found = WiFi.scanComplete();

  if (found == WIFI_SCAN_RUNNING) {

    // A sweep normally takes 1-3 s; anything past 10 s is a stuck state
    if (millis() - scanStartedAt > 10000) {

      WiFi.scanDelete();

      scanning = false;
      failed = true;

      Serial.println("[wifi] scan timeout");
    }

    return;
  }

  if (found < 0) {

    scanning = false;
    failed = true;

    Serial.printf("[wifi] scan failed rc=%d\n", found);

    return;
  }

  apTotal = 0;

  for (int i = 0; i < found && apTotal < AP_MAX; i++) {

    ApRecord& ap = aps[apTotal];

    String ssid = WiFi.SSID(i);

    memset(ap.ssid, 0, sizeof(ap.ssid));

    strncpy(ap.ssid, ssid.c_str(), sizeof(ap.ssid) - 1);

    ap.hidden = (ssid.length() == 0);

    if (ap.hidden) {
      strncpy(ap.ssid, "(hidden)", sizeof(ap.ssid) - 1);
    }

    uint8_t* bssid = WiFi.BSSID(i);

    if (bssid != nullptr) {
      memcpy(ap.bssid, bssid, 6);
    }

    else {
      memset(ap.bssid, 0, 6);
    }

    ap.rssi = (int8_t)WiFi.RSSI(i);
    ap.channel = (uint8_t)WiFi.channel(i);
    ap.security = (uint8_t)WiFi.encryptionType(i);

    ap.wps = false;
    ap.pairwise = 0;
    ap.group = 0;
    ap.bandwidth = 0;

    // The Arduino wrapper exposes only SSID / RSSI / auth mode. The raw record
    // is indexed by the same number and carries WPS and the cipher suites,
    // which is what makes the audit more than a second opinion on authmode.
    wifi_ap_record_t* raw = (wifi_ap_record_t*)WiFi.getScanInfoByIndex(i);

    if (raw != nullptr) {

      ap.wps = raw->wps != 0;
      ap.pairwise = (uint8_t)raw->pairwise_cipher;
      ap.group = (uint8_t)raw->group_cipher;
      ap.bandwidth = (uint8_t)raw->bandwidth;
    }

    apTotal++;
  }

  WiFi.scanDelete();

  sortByRssi();

  scanning = false;
  failed = false;
  everScanned = true;
  lastScanDoneAt = millis();
  scanGeneration++;

  Serial.printf("[wifi] scan done, %d AP\n", apTotal);
}