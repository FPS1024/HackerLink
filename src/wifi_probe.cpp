#include "../include/app.h"

#include <WiFi.h>
#include <esp_wifi.h>

// ==========================================================
// Probe-request sniffer.
//
// The callback runs in the Wi-Fi task and does the minimum: check the frame is
// a probe request on the channel the radio is parked on, pull the source
// address and the SSID element into stack buffers, then merge under a short
// critical section. No String, no allocation, no display work.
//
// One radio cannot hear thirteen channels at once, so the table is kept across
// a hop: the client you found on channel 6 is still there when the sweep comes
// back around.
// ==========================================================

static const unsigned long PROBE_DWELL_MS = 300;
static const int PROBE_CHANNELS = 13;

static ProbeClient clients[PROBE_MAX];
static int         clientCount = 0;

static int order[PROBE_MAX];
static int orderCount = 0;

static portMUX_TYPE probeMux = portMUX_INITIALIZER_UNLOCKED;

static volatile bool running = false;
static volatile int  curCh = 1;
static unsigned long lastHop = 0;
static unsigned long lastOrder = 0;

// ----------------------------------------------------------
// Table merge
// ----------------------------------------------------------

static void mergeProbe(const uint8_t* addr, int8_t rssi, uint8_t channel,
                       const char* ssid, int ssidLen, bool wildcard) {

  portENTER_CRITICAL(&probeMux);

  int idx = -1;

  for (int i = 0; i < clientCount; i++) {

    if (memcmp(clients[i].addr, addr, 6) == 0) {
      idx = i;
      break;
    }
  }

  if (idx < 0) {

    if (clientCount < PROBE_MAX) {

      idx = clientCount++;

    } else {

      // Table full: replace the coldest entry, which is the one that has been
      // quiet longest. A busy train platform should show the devices that are
      // actually talking, not the first sixteen that happened past.
      idx = 0;

      for (int i = 1; i < clientCount; i++) {

        if (clients[i].lastSeen < clients[idx].lastSeen) {
          idx = i;
        }
      }
    }

    memset(&clients[idx], 0, sizeof(ProbeClient));
    memcpy(clients[idx].addr, addr, 6);
    clients[idx].firstSeen = millis();
  }

  ProbeClient& c = clients[idx];

  c.rssi = rssi;
  c.channel = channel;
  c.lastSeen = millis();

  if (c.probes < 0xFFFF) {
    c.probes++;
  }

  if (ssidLen > 0 && ssidLen < PROBE_SSID_LEN) {

    // Remember what this client is looking for. Four entries is enough to
    // recognise a phone that carries a home, an office and a hotspot list;
    // a longer list would not fit on the panel anyway.
    bool known = false;

    for (int i = 0; i < c.ssidCount; i++) {

      if (strncmp(c.ssids[i], ssid, PROBE_SSID_LEN - 1) == 0) {
        known = true;
        break;
      }
    }

    if (!known && c.ssidCount < PROBE_SSID_MAX) {

      strncpy(c.ssids[c.ssidCount], ssid, PROBE_SSID_LEN - 1);
      c.ssids[c.ssidCount][PROBE_SSID_LEN - 1] = 0;
      c.ssidCount++;
    }
  }

  if (wildcard) {
    c.wildcard = true;
  }

  portEXIT_CRITICAL(&probeMux);
}

// ----------------------------------------------------------
// Sniffer callback
// ----------------------------------------------------------

static void probeCallback(void* buf, wifi_promiscuous_pkt_type_t type) {

  if (!running || type != WIFI_PKT_MGMT) {
    return;
  }

  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;

  if (pkt->rx_ctrl.sig_len < 24) {
    return;
  }

  // Frames queued before a channel change still carry the old channel
  if (pkt->rx_ctrl.channel != curCh) {
    return;
  }

  const uint8_t* p = pkt->payload;

  // Frame control: type 0 (management), subtype 4 (probe request), version 0
  if ((p[0] & 0xFC) != 0x40) {
    return;
  }

  // Probe request has no fixed body: sequence control ends at 24, then IEs
  int len = (int)pkt->rx_ctrl.sig_len;

  char ssid[PROBE_SSID_LEN];
  int  ssidLen = 0;
  bool wildcard = false;

  memset(ssid, 0, sizeof(ssid));

  int i = 24;

  while (i + 2 <= len) {

    uint8_t id = p[i];
    uint8_t elen = p[i + 1];

    if (i + 2 + elen > len) {
      break;
    }

    if (id == 0) {

      if (elen == 0) {
        wildcard = true;
      }

      else {

        ssidLen = elen < (PROBE_SSID_LEN - 1) ? elen : (PROBE_SSID_LEN - 1);
        memcpy(ssid, p + i + 2, ssidLen);
        ssid[ssidLen] = 0;

        // An SSID is arbitrary bytes, not text. Anything the 5x7 font cannot
        // draw becomes a dot, so the panel stays readable.
        for (int k = 0; k < ssidLen; k++) {

          if (ssid[k] < 0x20 || ssid[k] > 0x7E) {
            ssid[k] = '.';
          }
        }
      }

      break;
    }

    i += 2 + elen;
  }

  mergeProbe(p + 10, (int8_t)pkt->rx_ctrl.rssi, pkt->rx_ctrl.channel,
             ssid, ssidLen, wildcard);
}

// ----------------------------------------------------------
// Ordering
// ----------------------------------------------------------

static void rebuildOrder() {

  portENTER_CRITICAL(&probeMux);

  orderCount = 0;

  for (int i = 0; i < clientCount; i++) {

    int k = orderCount++;

    // Strongest first; among equals, the one heard most recently. Insertion
    // sort because the table is sixteen entries and this runs four times a
    // second.
    while (k > 0) {

      const ProbeClient& a = clients[order[k - 1]];
      const ProbeClient& b = clients[i];

      bool swap = (a.rssi < b.rssi) ||
                  (a.rssi == b.rssi && a.lastSeen < b.lastSeen);

      if (!swap) {
        break;
      }

      order[k] = order[k - 1];
      k--;
    }

    order[k] = i;
  }

  portEXIT_CRITICAL(&probeMux);
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void probeEnter() {

  if (running) {
    return;
  }

  portENTER_CRITICAL(&probeMux);
  clientCount = 0;
  orderCount = 0;
  portEXIT_CRITICAL(&probeMux);

  curCh = 1;
  lastHop = millis();
  lastOrder = 0;

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);

  wifi_promiscuous_filter_t filter = {};
  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;

  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(&probeCallback);
  esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(true);

  running = true;
}

void probeLeave() {

  if (!running) {
    return;
  }

  esp_wifi_set_promiscuous(false);

  WiFi.mode(WIFI_OFF);

  running = false;
}

void probePoll() {

  if (!running) {
    return;
  }

  unsigned long now = millis();

  if (now - lastHop >= PROBE_DWELL_MS) {

    lastHop = now;

    curCh++;

    if (curCh > PROBE_CHANNELS) {
      curCh = 1;
    }

    esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
  }

  if (now - lastOrder >= 250) {

    lastOrder = now;

    rebuildOrder();
  }
}

bool probeRunning() {
  return running;
}

int probeChannel() {
  return curCh;
}

int probeCount() {
  return orderCount;
}

const ProbeClient* probeAt(int i) {

  if (i < 0 || i >= orderCount) {
    return nullptr;
  }

  return &clients[order[i]];
}

void probeReset() {

  portENTER_CRITICAL(&probeMux);
  clientCount = 0;
  orderCount = 0;
  portEXIT_CRITICAL(&probeMux);
}
