// ==========================================================
// Access point, as an application.
//
// Two views: the switch, and the join QR. The rule the hardware depends on is
// enforced here rather than by the page: the access point only lives while this
// app is mounted. Entering always starts from off (the loader has already taken
// the radio back), and leaving stops it, so there is no path that leaves a
// hidden AP running behind another screen - including the OTA page, which needs
// the radio for its own upload server.
// ==========================================================

#include "../include/app.h"

enum {
  VIEW_SWITCH = 0,
  VIEW_QR = 1
};

static uint8_t s_view = VIEW_SWITCH;

static void appEnter(void) {

  radioIdle();
  apInfoStop();
  wifiScanLeave();
  cmLeave();
  waLeave();
  probeLeave();
  watchLeave();

  s_view = VIEW_SWITCH;
}

static void appLeave(void) {

  apModeStop();
}

static void appDraw(void) {

  if (s_view == VIEW_QR) {
    drawWifiApQrPage();
  }

  else {
    drawWifiApModePage();
  }
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_QR) {

    if (key == HL_KEY_BACK) {

      s_view = VIEW_SWITCH;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (key == HL_KEY_OK) {

    apModeToggle();   // the switch itself

    return HL_KEY_HANDLED;
  }

  // The QR only exists while the network is up; showing it otherwise would be a
  // code for a network nobody can join.
  if (key == HL_KEY_UP && apRunning()) {

    s_view = VIEW_QR;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_wifiap;

const hl_app_t hl_app_wifiap = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "wifi.ap",
  "Access Point",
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