// ==========================================================
// Channel Monitor, as an application.
//
// One view, one job: hop the 13 channels, count frames, draw bars. OK freezes
// the picture because a full sweep takes 3.2 s and a number that keeps being
// overwritten is impossible to read.
// ==========================================================

#include "../include/app.h"

static void appEnter(void) {

  radioIdle();
  apInfoStop();
  wifiScanLeave();
  waLeave();
  probeLeave();
  watchLeave();

  cmEnter();
}

static void appLeave(void) {

  cmLeave();
}

static void appDraw(void) {

  drawChannelMonitorPage();
}

static int8_t appKey(uint8_t key) {

  if (key == HL_KEY_OK) {

    cmTogglePause();

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_chanmon;

const hl_app_t hl_app_chanmon = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "wifi.chanmon",
  "Channel Monitor",
  &appCaps,
  appEnter,
  appLeave,
  nullptr,
  appKey,
  appDraw,
  HL_RADIO_WIFI,
  0,
  { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
};