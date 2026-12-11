#include "../include/app.h"

#include <WiFi.h>
#include <esp_wifi.h>

// ==========================================================
// Beacon parser for one access point.
//
// The sniffer callback runs in the Wi-Fi task, so it does the minimum: check the
// frame is a beacon or a probe response from the BSSID we asked for, walk the
// information elements, and set a flag. Nothing allocates.
// ==========================================================

static ApInfo info;

static uint8_t targetBssid[6];

static volatile bool frameSeen = false;
static bool sniffing = false;
static bool timedOut = false;

static uint32_t startedAt = 0;

static const uint32_t APINFO_TIMEOUT_MS = 2500;

const int IE_SSID          = 0;
const int IE_RATES         = 1;
const int IE_DS_PARAM      = 3;
const int IE_COUNTRY       = 7;
const int IE_HT_CAPS       = 45;
const int IE_RSN           = 48;
const int IE_EXT_RATES     = 50;
const int IE_VENDOR        = 221;

// ----------------------------------------------------------
// Element parsers
// ----------------------------------------------------------

static void parseRsn(const uint8_t* d, int len) {

  if (len < 2) {
    return;
  }

  info.hasRsn = true;

  int pos = 2;   // version

  if (pos + 4 > len) {
    return;
  }

  info.groupCipher = d[pos + 3];

  pos += 4;

  if (pos + 2 > len) {
    return;
  }

  int pairwise = d[pos] | (d[pos + 1] << 8);

  pos += 2;

  if (pairwise > 0 && pos + 4 <= len) {
    info.pairwiseCipher = d[pos + 3];
  }

  pos += pairwise * 4;

  if (pos + 2 > len) {
    return;
  }

  int akmCount = d[pos] | (d[pos + 1] << 8);

  pos += 2;

  if (akmCount > 0 && pos + 4 <= len) {
    info.akm = d[pos + 3];
  }

  if (akmCount > 1 && pos + 8 <= len) {
    info.akmExtra = d[pos + 7];
  }

  pos += akmCount * 4;

  // RSN capabilities: bit 6 = MFP required, bit 7 = MFP capable
  if (pos + 2 <= len) {

    uint16_t caps = d[pos] | (d[pos + 1] << 8);

    info.mfpr = (caps & 0x0040) != 0;
    info.mfpc = (caps & 0x0080) != 0;
  }
}

static void parseElements(const uint8_t* p, int len) {

  int i = 0;

  while (i + 2 <= len) {

    uint8_t id = p[i];
    uint8_t elen = p[i + 1];

    if (i + 2 + elen > len) {
      break;
    }

    const uint8_t* d = p + i + 2;

    switch (id) {

      case IE_RATES:
      case IE_EXT_RATES:

        for (int k = 0; k < elen; k++) {

          float rate = (d[k] & 0x7F) * 0.5f;

          if (rate > info.maxRate) {
            info.maxRate = rate;
          }
        }

        break;

      case IE_DS_PARAM:

        if (elen >= 1) {
          info.channel = d[0];
        }

        break;

      case IE_COUNTRY:

        if (elen >= 3) {

          info.country[0] = (char)d[0];
          info.country[1] = (char)d[1];
          info.country[2] = 0;

          info.hasCountry = true;
        }

        break;

      case IE_HT_CAPS:

        info.hasHt = true;

        // Supported channel width set: 0 = 20 MHz only, 1 = 20/40 MHz
        if (elen >= 2) {

          uint16_t caps = d[0] | (d[1] << 8);

          info.ht40 = ((caps >> 1) & 0x03) != 0;
        }

        break;

      case IE_RSN:

        parseRsn(d, elen);

        break;

      case IE_VENDOR:

        if (elen >= 3 && info.vendorCount < 3) {

          memcpy(info.vendorOui[info.vendorCount], d, 3);

          info.vendorCount++;
        }

        break;

      default:
        break;
    }

    i += 2 + elen;
  }
}

// ----------------------------------------------------------
// Sniffer callback: 802.11 header 24 bytes, then the 12 fixed beacon bytes
// (timestamp 8, interval 2, capability 2), then the element chain.
// ----------------------------------------------------------

static void sniffCallback(void* buf, wifi_promiscuous_pkt_type_t type) {

  if (frameSeen || type != WIFI_PKT_MGMT) {
    return;
  }

  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;

  const uint8_t* p = pkt->payload;

  int len = (int)pkt->rx_ctrl.sig_len - 4;   // drop the trailing FCS

  if (len < 36) {
    return;
  }

  uint8_t fc0 = p[0];

  bool isBeacon = ((fc0 >> 4) & 0x0F) == 0x08 && (fc0 & 0x03) == 0x00;
  bool isProbeResp = ((fc0 >> 4) & 0x0F) == 0x05 && (fc0 & 0x03) == 0x00;

  if (!isBeacon && !isProbeResp) {
    return;
  }

  // BSSID sits at offset 16, which is what identifies the AP
  if (memcmp(p + 16, targetBssid, 6) != 0) {
    return;
  }

  info.channel = pkt->rx_ctrl.channel;
  info.rssi = pkt->rx_ctrl.rssi;

  info.beaconInterval = (uint16_t)(p[32] | (p[33] << 8));
  info.capability = (uint16_t)(p[34] | (p[35] << 8));

  parseElements(p + 36, len - 36);

  // DTIM lives in the TIM element (id 5), second byte after the count/period
  int i = 36;

  while (i + 2 <= len) {

    uint8_t id = p[i];
    uint8_t elen = p[i + 1];

    if (i + 2 + elen > len) {
      break;
    }

    if (id == 5 && elen >= 2) {
      info.dtim = p[i + 3];
      break;
    }

    i += 2 + elen;
  }

  info.valid = true;
  frameSeen = true;
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void apInfoStart(const ApRecord* ap) {

  apInfoStop();

  memset(&info, 0, sizeof(info));

  info.channel = 0;
  info.rssi = -127;
  info.valid = false;

  frameSeen = false;
  timedOut = false;

  if (ap == nullptr) {
    return;
  }

  memcpy(targetBssid, ap->bssid, 6);

  WiFi.mode(WIFI_STA);

  // Park on the AP channel; the sniffer only sees what the radio is tuned to
  esp_wifi_set_channel(ap->channel, WIFI_SECOND_CHAN_NONE);

  wifi_promiscuous_filter_t filter = {};

  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;

  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(&sniffCallback);
  esp_wifi_set_promiscuous(true);

  sniffing = true;
  startedAt = millis();
}

void apInfoPoll() {

  if (!sniffing) {
    return;
  }

  if (frameSeen) {

    esp_wifi_set_promiscuous(false);

    sniffing = false;

    return;
  }

  if (millis() - startedAt > APINFO_TIMEOUT_MS) {

    esp_wifi_set_promiscuous(false);

    sniffing = false;
    timedOut = true;
  }
}

void apInfoStop() {

  if (sniffing) {

    esp_wifi_set_promiscuous(false);

    sniffing = false;
  }
}

bool apInfoRunning() {
  return sniffing;
}

bool apInfoFailed() {
  return timedOut && !info.valid;
}

const ApInfo& apInfoData() {
  return info;
}

const char* apCipherText(uint8_t type) {

  switch (type) {

    case 1: return "WEP40";
    case 2: return "TKIP";
    case 4: return "CCMP";
    case 5: return "WEP104";
    case 8: return "GCMP";
    case 9: return "GCMP256";
    default: return "-";
  }
}

const char* apAkmText(uint8_t type) {

  switch (type) {

    case 1:  return "802.1X";
    case 2:  return "PSK";
    case 3:  return "FT-8021X";
    case 4:  return "FT-PSK";
    case 6:  return "PSK-SHA256";
    case 8:  return "SAE";
    case 9:  return "FT-SAE";
    case 18: return "OWE";
    default: return "-";
  }
}

const char* apSecurityText(const ApInfo& ap) {

  if (!ap.hasRsn) {

    if (ap.capability & 0x0010) {
      return "WEP";
    }

    return "OPEN";
  }

  // WPA3 transition mode advertises PSK and SAE side by side
  if (ap.akm == 8 || ap.akmExtra == 8) {

    if (ap.akm == 2 || ap.akmExtra == 2) {
      return "WPA2/WPA3";
    }

    return "WPA3";
  }

  if (ap.akm == 1) {
    return "WPA2-ENT";
  }

  if (ap.akm == 2) {
    return "WPA2";
  }

  return apAkmText(ap.akm);
}