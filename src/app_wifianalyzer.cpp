// ==========================================================
// Wi-Fi Analyzer, as an application.
//
// The waterfall. Same hop-and-count engine as the channel monitor, but the
// result is a column of 13 channel counts per sweep instead of bars, kept in a
// ring so the last ~35 seconds stay on screen. OK clears it: after moving the
// board the old streaks are only misleading.
// ==========================================================

#include "../include/app.h"

static void appEnter(void) {

  radioIdle();
  apInfoStop();
  wifiScanLeave();
  cmLeave();
  probeLeave();
  watchLeave();

  waEnter();
}

static void appLeave(void) {

  waLeave();
}

static void appDraw(void) {

  drawWifiAnalyzerPage();
}

static int8_t appKey(uint8_t key) {

  if (key == HL_KEY_OK) {

    waReset();

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_wifianalyzer;

const hl_app_t hl_app_wifianalyzer = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "wifi.analyzer",
  "Wi-Fi Analyzer",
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