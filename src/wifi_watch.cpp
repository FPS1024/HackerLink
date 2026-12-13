#include "../include/app.h"

#include <WiFi.h>
#include <esp_wifi.h>

// ==========================================================
// Deauthentication / disassociation monitor.
//
// The callback only checks the frame control, reads the transmitter and the
// reason code, and bumps a counter. Everything else - the rolling rate, the
// alert state, the sorted offender list - is computed in watchPoll(), where
// taking a few microseconds cannot delay a Wi-Fi task.
//
// The rolling window is ten one-second buckets, each stamped with its second
// number. A bucket is cleared the first time it is written in a new second, so
// no timer has to run and a gap in traffic simply ages out of the sum.
// ==========================================================

static const unsigned long WATCH_DWELL_MS = 300;
static const int WATCH_CHANNELS = 13;

struct Bucket {
  uint32_t sec;
  uint16_t count;
};

static WatchSource sources[WATCH_MAX_SOURCES];
static int sourceCount = 0;

static int order[WATCH_MAX_SOURCES];
static int orderCount = 0;

static Bucket buckets[WATCH_WINDOW_SEC];

static portMUX_TYPE watchMux = portMUX_INITIALIZER_UNLOCKED;

static volatile uint32_t deauthTotal = 0;
static volatile uint32_t disassocTotal = 0;

static uint16_t windowFrames = 0;
static uint8_t  status = 0;

static volatile bool running = false;
static volatile int  curCh = 1;
static unsigned long lastHop = 0;
static unsigned long lastOrder = 0;

// ----------------------------------------------------------
// Table merge
// ----------------------------------------------------------

static void mergeFrame(uint8_t subtype, const uint8_t* src,
                       const uint8_t* dst, const uint8_t* bssid,
                       uint8_t channel, uint8_t reason) {

  uint32_t sec = millis() / 1000;
  int b = (int)(sec % WATCH_WINDOW_SEC);

  portENTER_CRITICAL(&watchMux);

  if (subtype == 12) {
    deauthTotal++;
  }

  else {
    disassocTotal++;
  }

  if (buckets[b].sec != sec) {

    buckets[b].sec = sec;
    buckets[b].count = 0;
  }

  if (buckets[b].count < 0xFFFF) {
    buckets[b].count++;
  }

  int idx = -1;

  for (int i = 0; i < sourceCount; i++) {

    if (memcmp(sources[i].addr, src, 6) == 0) {
      idx = i;
      break;
    }
  }

  if (idx < 0) {

    if (sourceCount < WATCH_MAX_SOURCES) {

      idx = sourceCount++;

    } else {

      // Keep the loudest offenders: replace the quietest, then the oldest.
      idx = 0;

      for (int i = 1; i < sourceCount; i++) {

        if (sources[i].count < sources[idx].count ||
            (sources[i].count == sources[idx].count &&
             sources[i].lastSeen < sources[idx].lastSeen)) {
          idx = i;
        }
      }
    }

    memset(&sources[idx], 0, sizeof(WatchSource));
    memcpy(sources[idx].addr, src, 6);
  }

  WatchSource& s = sources[idx];

  s.count++;
  s.lastSeen = millis();
  s.channel = channel;
  s.lastReason = reason;
  s.lastSubtype = subtype;

  memcpy(s.victim, dst, 6);
  memcpy(s.bssid, bssid, 6);

  if (dst[0] == 0xFF && dst[1] == 0xFF && dst[2] == 0xFF &&
      dst[3] == 0xFF && dst[4] == 0xFF && dst[5] == 0xFF) {
    s.broadcast = true;
  }

  portEXIT_CRITICAL(&watchMux);
}

// ----------------------------------------------------------
// Sniffer callback
// ----------------------------------------------------------

static void watchCallback(void* buf, wifi_promiscuous_pkt_type_t type) {

  if (!running || type != WIFI_PKT_MGMT) {
    return;
  }

  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;

  if (pkt->rx_ctrl.sig_len < 26) {
    return;
  }

  if (pkt->rx_ctrl.channel != curCh) {
    return;
  }

  const uint8_t* p = pkt->payload;

  // Type 0 (management), subtype 10 (disassoc) or 12 (deauth)
  if ((p[0] & 0x0C) != 0) {
    return;
  }

  uint8_t subtype = (p[0] >> 4) & 0x0F;

  if (subtype != 10 && subtype != 12) {
    return;
  }

  // The body of both frames is a two-byte reason code after the 24-byte
  // header, so a frame shorter than 26 bytes cannot carry one.
  uint8_t reason = (uint8_t)(p[24] | (p[25] << 8));

  mergeFrame(subtype, p + 10, p + 4, p + 16,
             pkt->rx_ctrl.channel, reason);
}

// ----------------------------------------------------------
// Ordering and rate
// ----------------------------------------------------------

static void rebuildOrder() {

  portENTER_CRITICAL(&watchMux);

  orderCount = 0;

  for (int i = 0; i < sourceCount; i++) {

    int k = orderCount++;

    while (k > 0) {

      const WatchSource& a = sources[order[k - 1]];
      const WatchSource& b = sources[i];

      bool swap = (a.count < b.count) ||
                  (a.count == b.count && a.lastSeen < b.lastSeen);

      if (!swap) {
        break;
      }

      order[k] = order[k - 1];
      k--;
    }

    order[k] = i;
  }

  portEXIT_CRITICAL(&watchMux);
}

static void updateWindow() {

  uint32_t nowSec = millis() / 1000;
  uint16_t sum = 0;

  portENTER_CRITICAL(&watchMux);

  for (int i = 0; i < WATCH_WINDOW_SEC; i++) {

    // A bucket older than the window is not part of it. Unsigned subtraction
    // keeps this correct across the millis() wrap.
    if (nowSec - buckets[i].sec < (uint32_t)WATCH_WINDOW_SEC) {
      sum += buckets[i].count;
    }
  }

  portEXIT_CRITICAL(&watchMux);

  windowFrames = sum;

  if (sum >= 15) {
    status = 2;
  }

  else if (sum >= 5) {
    status = 1;
  }

  else {
    status = 0;
  }
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void watchEnter() {

  if (running) {
    return;
  }

  watchReset();

  curCh = 1;
  lastHop = millis();
  lastOrder = 0;

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);

  wifi_promiscuous_filter_t filter = {};
  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;

  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(&watchCallback);
  esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(true);

  running = true;
}

void watchLeave() {

  if (!running) {
    return;
  }

  esp_wifi_set_promiscuous(false);

  WiFi.mode(WIFI_OFF);

  running = false;
}

void watchPoll() {

  if (!running) {
    return;
  }

  unsigned long now = millis();

  if (now - lastHop >= WATCH_DWELL_MS) {

    lastHop = now;

    curCh++;

    if (curCh > WATCH_CHANNELS) {
      curCh = 1;
    }

    esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
  }

  if (now - lastOrder >= 250) {

    lastOrder = now;

    updateWindow();
    rebuildOrder();
  }
}

bool watchRunning() {
  return running;
}

int watchChannel() {
  return curCh;
}

uint32_t watchDeauthTotal() {
  return deauthTotal;
}

uint32_t watchDisassocTotal() {
  return disassocTotal;
}

uint16_t watchWindowFrames() {
  return windowFrames;
}

uint8_t watchStatus() {
  return status;
}

int watchCount() {
  return orderCount;
}

const WatchSource* watchAt(int i) {

  if (i < 0 || i >= orderCount) {
    return nullptr;
  }

  return &sources[order[i]];
}

void watchReset() {

  portENTER_CRITICAL(&watchMux);

  sourceCount = 0;
  orderCount = 0;

  deauthTotal = 0;
  disassocTotal = 0;

  memset(buckets, 0, sizeof(buckets));
  memset(sources, 0, sizeof(sources));

  portEXIT_CRITICAL(&watchMux);

  windowFrames = 0;
  status = 0;
}

const char* watchReasonText(uint8_t reason) {

  switch (reason) {

    case 1:  return "UNSPECIFIED";
    case 2:  return "AUTH EXPIRED";
    case 3:  return "LEAVING";
    case 4:  return "INACTIVITY";
    case 5:  return "AP UNABLE";
    case 6:  return "CLASS 2 FRAME";
    case 7:  return "CLASS 3 FRAME";
    case 8:  return "LEAVING BSS";
    case 9:  return "NOT AUTHED";
    case 10: return "NOT ASSOCIATED";
    case 11: return "POWER CAP";
    case 12: return "BAD IE";
    case 13: return "MIC FAILURE";
    case 14: return "4-WAY TIMEOUT";
    case 15: return "GROUP KEY TIMEOUT";
    case 16: return "DIFFERENT IE";
    case 17: return "BAD GROUP CIPHER";
    case 18: return "BAD PAIRWISE CIPHER";
    case 19: return "BAD AKMP";
    case 20: return "UNSUPPORTED RSN";
    case 21: return "BAD RSN CAP";
    case 22: return "802.1X FAILED";
    case 23: return "CIPHER REJECTED";
    default: return "?";
  }
}
