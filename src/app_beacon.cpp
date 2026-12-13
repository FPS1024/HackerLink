// ==========================================================
// Beacon Lab, as an application.
//
// Only the advertisements that decoded as a beacon reach this list, and opening
// one lands on the payload page rather than the identity page: what the beacon
// says is the whole reason to look at it.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_BT

enum {
  VIEW_LIST = 0,
  VIEW_DEVICE = 1
};

static uint8_t s_view = VIEW_LIST;

static void appEnter(void) {

  radioIdle();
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

  else {
    drawBleBeaconPage();
  }
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_DEVICE) {

    if (key == HL_KEY_UP || key == HL_KEY_DOWN) {

      bleDevPage = (bleDevPage + 1) % 4;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_LIST;

      return HL_KEY_HANDLED;
    }

    // OK on a beacon payload is deliberately inert: the signal graph is a
    // scanner feature, and a beacon that stops advertising mid-graph says
    // nothing about the beacon.
    return HL_KEY_IGNORED;
  }

  int count = bleBeaconCount();

  if (key == HL_KEY_UP && count > 0) {

    bleIndex = (bleIndex + count - 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_DOWN && count > 0) {

    bleIndex = (bleIndex + 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_OK && count > 0) {

    const BleDevice* d = bleBeaconAt(bleIndex);

    if (d == nullptr) {
      return HL_KEY_IGNORED;
    }

    memcpy(bleDevAddr, d->addr, 6);

    bleDevSet = true;
    bleDevPage = 1;   // payload first

    s_view = VIEW_DEVICE;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_beacon;

const hl_app_t hl_app_beacon = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.beacon",
  "Beacon Lab",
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