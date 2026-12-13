#include "../include/app.h"

#include <WiFi.h>
#include <esp_wifi.h>

// ==========================================================
// Wi-Fi analyzer (waterfall).
//
// The radio work is the same as the channel monitor: hop, count, hop. The
// difference is what happens to the counts. Here the thirteen counts of one
// sweep are pushed into a column of a ring buffer and the whole picture shifts
// one pixel left, so a channel that is only occasionally active leaves a
// broken streak instead of a stable bar.
//
// Density is quantised to four levels because the panel has no greyscale; the
// drawing layer turns the level into 1, 2 or 3 lit rows of a 2 x 3 px cell.
// ==========================================================

static const unsigned long WA_DWELL_MS = 45;   // per channel, ~0.6 s per column

// Density thresholds: frames heard while the radio sat on one channel.
// A single beaconing access point yields roughly one frame every 100 ms, so
// most quiet channels land in level 0-1 and real traffic climbs fast.
static const uint32_t WA_LEVEL1 = 1;
static const uint32_t WA_LEVEL2 = 3;
static const uint32_t WA_LEVEL3 = 7;

// "map" would collide with the Arduino map() macro target, hence hist
static uint8_t hist[WA_COLS][WA_CHANNELS];  // ring buffer of finished columns
static uint8_t pending[WA_CHANNELS];        // column being filled

static int rot = 0;      // index of the oldest column once the ring is full
static int filled = 0;   // columns written so far, saturates at WA_COLS

static uint32_t sweepFrames[WA_CHANNELS];   // per channel, current sweep
static uint32_t sweepTotal = 0;
static float    fps = 0.0f;
static int      busy = 0;

static volatile uint32_t live = 0;

static int      curCh = 1;
static bool     running = false;

static unsigned long dwellStart = 0;
static unsigned long sweepStart = 0;

// ----------------------------------------------------------
// Sniffer callback
// ----------------------------------------------------------

static void waCallback(void* buf, wifi_promiscuous_pkt_type_t type) {

  if (!running) {
    return;
  }

  if (type == WIFI_PKT_MISC) {
    return;
  }

  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;

  if (pkt->rx_ctrl.sig_len < 10) {
    return;
  }

  if (pkt->rx_ctrl.channel != curCh) {
    return;
  }

  live++;
}

// ----------------------------------------------------------
// Helpers
// ----------------------------------------------------------

static uint8_t levelOf(uint32_t frames) {

  if (frames >= WA_LEVEL3) {
    return 3;
  }

  if (frames >= WA_LEVEL2) {
    return 2;
  }

  if (frames >= WA_LEVEL1) {
    return 1;
  }

  return 0;
}

static void commitColumn() {

  for (int i = 0; i < WA_CHANNELS; i++) {
    hist[rot][i] = pending[i];
  }

  rot = (rot + 1) % WA_COLS;

  if (filled < WA_COLS) {
    filled++;
  }

  uint32_t total = 0;
  int      best = 0;
  uint32_t bestFrames = 0;

  for (int i = 0; i < WA_CHANNELS; i++) {

    total += sweepFrames[i];

    if (sweepFrames[i] > bestFrames) {
      bestFrames = sweepFrames[i];
      best = i + 1;
    }
  }

  sweepTotal = total;
  busy = best;

  unsigned long elapsed = millis() - sweepStart;

  sweepStart = millis();

  if (elapsed > 0) {
    fps = (float)total * 1000.0f / (float)elapsed;
  }
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void waEnter() {

  if (running) {
    return;
  }

  waReset();

  curCh = 1;
  filled = 0;
  rot = 0;

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);

  wifi_promiscuous_filter_t filter = {};

  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;

  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(&waCallback);
  esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(true);

  running = true;

  dwellStart = millis();
  sweepStart = millis();
}

void waLeave() {

  if (!running) {
    return;
  }

  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);

  running = false;

  WiFi.mode(WIFI_OFF);
}

bool waRunning() {
  return running;
}

void waReset() {

  for (int c = 0; c < WA_COLS; c++) {

    for (int i = 0; i < WA_CHANNELS; i++) {
      hist[c][i] = 0;
    }
  }

  for (int i = 0; i < WA_CHANNELS; i++) {
    pending[i] = 0;
    sweepFrames[i] = 0;
  }

  filled = 0;
  rot = 0;
  live = 0;
  sweepTotal = 0;
  fps = 0.0f;
  busy = 0;

  dwellStart = millis();
  sweepStart = millis();
}

void waPoll() {

  if (!running) {
    return;
  }

  if (millis() - dwellStart < WA_DWELL_MS) {
    return;
  }

  uint32_t count = live;

  live = 0;
  dwellStart = millis();

  int index = curCh - 1;

  pending[index] = levelOf(count);
  sweepFrames[index] = count;

  if (curCh >= WA_CHANNELS) {

    curCh = 1;

    commitColumn();

  } else {

    curCh++;
  }

  esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
}

uint8_t waLevel(int col, int channelIndex) {

  if (col < 0 || col >= filled) {
    return 0;
  }

  if (channelIndex < 0 || channelIndex >= WA_CHANNELS) {
    return 0;
  }

  // rot is the next write slot, so the oldest column sits filled slots behind
  // it. While the ring is still filling that lands on 0, which is what makes
  // the first columns appear at the left edge instead of in the middle.
  int base = (rot - filled + WA_COLS) % WA_COLS;

  int index = (base + col) % WA_COLS;

  return hist[index][channelIndex];
}

int waFilled() {
  return filled;
}

int waBusyChannel() {
  return busy;
}

float waFramesPerSecond() {
  return fps;
}