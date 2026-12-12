// ==========================================================
// BLE signal monitor, as an application.
//
// The graph follows one pinned address. Which device that is depends on what the
// user opened before: the menu entry keeps whatever was pinned last, so coming
// here from the sub-GHz side of the tree still shows the device that was
// selected in the scanner, and a first visit with nothing pinned says so.
//
// The scan has to run for the graph to move, so enter() starts it - this is the
// one BLE view that is useless without fresh advertisements.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_BT

static void appEnter(void) {

  rawDisarm();
  btClassicLeave();

  bleScanEnter();
}

static void appLeave(void) {

  bleScanLeave();
}

static void appDraw(void) {

  drawBleSignalPage();
}

static int8_t appKey(uint8_t key) {

  if (key == HL_KEY_OK) {

    blePin(blePinned());   // drop the history, keep following the same address

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_signal;

const hl_app_t hl_app_signal = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.signal",
  "Signal Monitor",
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