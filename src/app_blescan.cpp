// ==========================================================
// BLE scanner, as an application.
//
// Three views, one scan: the list of advertisers, the device it points at, and
// the RSSI graph for that device. The address is what travels between views,
// never a pointer into the table - the table reuses slots, and a detail screen
// that suddenly describes a different device is worse than one that says GONE.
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

  radioIdle();
  btClassicLeave();

  bleScanEnter();

  s_view = VIEW_LIST;
}

static void appLeave(void) {

  bleScanLeave();   // the table survives, the scan does not
}

static void openDevice(const BleDevice* device, bool payloadFirst) {

  if (device == nullptr) {
    return;
  }

  memcpy(bleDevAddr, device->addr, 6);

  bleDevSet = true;
  bleDevPage = payloadFirst ? 1 : 0;

  s_view = VIEW_DEVICE;
}

static void appDraw(void) {

  if (s_view == VIEW_DEVICE) {
    drawBleDevPage();
  }

  else if (s_view == VIEW_SIGNAL) {
    drawBleSignalPage();
  }

  else {
    drawBleScanPage();
  }
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_LIST) {

    int count = bleVisibleCount();

    if (key == HL_KEY_UP && count > 0) {

      bleIndex = (bleIndex + count - 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN && count > 0) {

      bleIndex = (bleIndex + 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK && count > 0) {

      openDevice(bleVisibleAt(bleIndex), false);

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_DEVICE) {

    if (key == HL_KEY_UP || key == HL_KEY_DOWN) {

      bleDevPage = (bleDevPage + 1) % 4;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK) {

      const BleDevice* d = bleByAddr(bleDevAddr);

      if (d == nullptr) {
        d = bleVisibleAt(bleIndex);
      }

      blePin(d);

      s_view = VIEW_SIGNAL;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_LIST;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  // VIEW_SIGNAL
  if (key == HL_KEY_OK) {

    blePin(blePinned());   // start the graph again from now

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_BACK) {

    s_view = VIEW_DEVICE;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_blescan;

const hl_app_t hl_app_blescan = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.blescan",
  "BLE Scanner",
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