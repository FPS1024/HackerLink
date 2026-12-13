#include "../include/app.h"

#include <WiFi.h>
#include <esp_wifi.h>

// ==========================================================
// Channel monitor.
//
// The callback runs in the Wi-Fi task and only bumps a counter; everything
// else happens in cmPoll(). Nothing allocates, nothing blocks.
//
// Counting frames is enough for a spectrum view: a channel with five access
// points produces five beacon streams at ~10 Hz plus whatever the clients do,
// so the bar height follows the number of radios sharing that channel.
// ==========================================================

static const unsigned long CM_DWELL_MS = 250;   // per channel, 3.2 s per sweep

static uint16_t bars[CM_CHANNELS];   // last count per channel, index 0 = ch 1

static volatile uint32_t live = 0;   // frames heard since the channel changed

static uint32_t sweepTotal = 0;      // frames in the last completed sweep
static float    fps = 0.0f;

static int      curCh = 1;
static uint32_t sweepNo = 0;

static bool running = false;
static bool paused = false;

static unsigned long dwellStart = 0;
static unsigned long sweepStart = 0;

// ----------------------------------------------------------
// Sniffer callback
// ----------------------------------------------------------

static void cmCallback(void* buf, wifi_promiscuous_pkt_type_t type) {

  if (!running || paused) {
    return;
  }

  // Block ack, CTS and other radio housekeeping: they say something about
  // how busy the channel is, but they are not traffic anyone can see.
  if (type == WIFI_PKT_MISC) {
    return;
  }

  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;

  if (pkt->rx_ctrl.sig_len < 10) {
    return;
  }

  // Frames queued just before the channel change still carry the old channel
  if (pkt->rx_ctrl.channel != curCh) {
    return;
  }

  live++;
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void cmEnter() {

  if (running) {
    return;
  }

  for (int i = 0; i < CM_CHANNELS; i++) {
    bars[i] = 0;
  }

  live = 0;
  sweepTotal = 0;
  fps = 0.0f;
  sweepNo = 0;
  curCh = 1;
  paused = false;

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);

  wifi_promiscuous_filter_t filter = {};

  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;

  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(&cmCallback);
  esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(true);

  running = true;

  dwellStart = millis();
  sweepStart = millis();
}

void cmLeave() {

  if (!running) {
    return;
  }

  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);

  running = false;
  paused = false;

  // One radio: hand it back, or the coexistence timers disturb sub-GHz capture
  WiFi.mode(WIFI_OFF);
}

void cmPoll() {

  if (!running || paused) {
    return;
  }

  if (millis() - dwellStart < CM_DWELL_MS) {
    return;
  }

  uint32_t count = live;

  if (count > 9999) {
    count = 9999;
  }

  bars[curCh - 1] = (uint16_t)count;

  live = 0;
  dwellStart = millis();

  if (curCh >= CM_CHANNELS) {

    curCh = 1;

    uint32_t total = 0;

    for (int i = 0; i < CM_CHANNELS; i++) {
      total += bars[i];
    }

    sweepTotal = total;

    unsigned long elapsed = millis() - sweepStart;

    sweepStart = millis();

    if (elapsed > 0) {
      fps = (float)total * 1000.0f / (float)elapsed;
    }

    sweepNo++;

  } else {

    curCh++;
  }

  esp_wifi_set_channel(curCh, WIFI_SECOND_CHAN_NONE);
}

bool cmPaused() {
  return paused;
}

bool cmRunning() {
  return running;
}

void cmTogglePause() {

  paused = !paused;

  // Restart both timers so the picture does not jump after a pause
  dwellStart = millis();
  sweepStart = millis();

  live = 0;
}

int cmFramesAt(int index) {

  if (index < 0 || index >= CM_CHANNELS) {
    return 0;
  }

  // The bar under the sweep grows while the radio sits there
  if (!paused && index == curCh - 1) {
    return (int)live;
  }

  return (int)bars[index];
}

int cmSweepMax() {

  int maxv = 0;

  for (int i = 0; i < CM_CHANNELS; i++) {

    int v = cmFramesAt(i);

    if (v > maxv) {
      maxv = v;
    }
  }

  return maxv;
}

int cmCurrentChannel() {
  return curCh;
}

uint32_t cmSweepCount() {
  return sweepNo;
}

float cmFramesPerSecond() {
  return fps;
}