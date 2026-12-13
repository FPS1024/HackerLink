// ==========================================================
// Wi-Fi scanner, as an application.
//
// Three views behind one app: the list, the selected network, and the beacon
// view that decodes what it is shouting. They used to be three pages in the
// page enum, which meant three switch cases and three places to forget that a
// sniffer was still running. Here they are local: switching view cannot touch
// the radio at all.
// ==========================================================

#include "../include/app.h"

enum {
  VIEW_LIST = 0,
  VIEW_AP = 1,
  VIEW_INFO = 2
};

static uint8_t s_view = VIEW_LIST;

static void appEnter(void) {

  // Same order the legacy page dispatch used: free the other front ends first,
  // then start the scan.
  radioIdle();
  apInfoStop();
  cmLeave();
  waLeave();
  probeLeave();
  watchLeave();

  wifiScanEnter();

  s_view = VIEW_LIST;
}

static void appLeave(void) {

  wifiScanLeave();   // the radio goes off with the screen, as it always did
  apInfoStop();
}

static void openInfo(void) {

  const ApRecord* ap = apAt(wifiApIndex);

  if (ap == nullptr) {
    return;
  }

  radioIdle();

  apInfoPage = 0;
  apInfoStart(ap);

  s_view = VIEW_INFO;
}

static void appDraw(void) {

  if (s_view == VIEW_AP) {
    drawWifiApPage();
  }

  else if (s_view == VIEW_INFO) {
    drawWifiApInfoPage();
  }

  else {
    drawWifiScanPage();
  }
}

static int8_t moveCursor(int delta) {

  int count = apCount();

  if (count <= 0) {
    return HL_KEY_IGNORED;
  }

  wifiApIndex = (wifiApIndex + count + delta) % count;

  return HL_KEY_HANDLED;
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_LIST) {

    if (key == HL_KEY_UP) {
      return moveCursor(-1);
    }

    if (key == HL_KEY_DOWN) {
      return moveCursor(1);
    }

    if (key == HL_KEY_OK && apCount() > 0) {

      s_view = VIEW_AP;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_AP) {

    if (key == HL_KEY_UP) {
      return moveCursor(-1);
    }

    if (key == HL_KEY_DOWN) {
      return moveCursor(1);
    }

    if (key == HL_KEY_OK) {

      openInfo();

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_LIST;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  // VIEW_INFO: the beacon dump. OK restarts the capture, UP/DOWN turn its pages,
  // BACK returns to the network it came from.
  if (key == HL_KEY_UP) {

    apInfoPage = (apInfoPage + 2) % 3;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_DOWN) {

    apInfoPage = (apInfoPage + 1) % 3;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_OK) {

    openInfo();

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_BACK) {

    apInfoStop();

    s_view = VIEW_AP;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_wifiscan;

const hl_app_t hl_app_wifiscan = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "wifi.scan",
  "Network Scanner",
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