// ==========================================================
// Device Explorer, as an application.
//
// Everything the table has heard this session, busiest first, with the ones that
// went quiet marked. The scan keeps running while it is open: an explorer that
// stops discovering is just a log.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_BT

enum {
  VIEW_LIST = 0,
  VIEW_DEVICE = 1,
  VIEW_SIGNAL = 2
};

static uint8_t s_view = VIEW_LIST;

static void appEnter(void) {

  rawDisarm();
  btClassicLeave();

  bleScanEnter();

  s_view = VIEW_LIST;
  bleIndex = 0;
  bleTop = 0;
}

static void appLeave(void) {

  bleScanLeave();
}

static void appDraw(void) {

  if (s_view == VIEW_DEVICE) {
    drawBleDevPage();
  }

  else if (s_view == VIEW_SIGNAL) {
    drawBleSignalPage();
  }

  else {
    drawBleExplorerPage();
  }
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_DEVICE) {

    if (key == HL_KEY_UP || key == HL_KEY_DOWN) {

      bleDevPage = (bleDevPage + 1) % 2;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK) {

      blePin(bleByAddr(bleDevAddr));

      s_view = VIEW_SIGNAL;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_LIST;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_SIGNAL) {

    if (key == HL_KEY_OK) {

      blePin(blePinned());

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_DEVICE;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  int count = bleKnownCount();

  if (key == HL_KEY_UP && count > 0) {

    bleIndex = (bleIndex + count - 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_DOWN && count > 0) {

    bleIndex = (bleIndex + 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_OK && count > 0) {

    const BleDevice* d = bleKnownAt(bleIndex);

    if (d == nullptr) {
      return HL_KEY_IGNORED;
    }

    memcpy(bleDevAddr, d->addr, 6);

    bleDevSet = true;
    bleDevPage = 0;

    s_view = VIEW_DEVICE;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_bleexplorer;

const hl_app_t hl_app_bleexplorer = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.explorer",
  "Device Explorer",
  &appCaps,
  appEnter,
  appLeave,
  nullptr,
  appKey,
  appDraw,
  HL_RADIO_BT,
  0,
  { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
};

#endif   // HL_ENABLE_BT