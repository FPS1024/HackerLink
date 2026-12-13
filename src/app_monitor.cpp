// ==========================================================
// Signal Monitor, as an application.
//
// The cross-module live view: it listens on CC1101 and never stores a record.
// That "never stores" part is a promise the capture path relies on, so it is
// set here, on entry, instead of being left to whichever menu opened the page.
//
// Draws through drawMonitorPage() in ui.cpp. The sweep itself is driven by
// scanRawBuffer() and the auto-scan timer in the main loop, both of which only
// run while radioMode is RMODE_OOK_RX - which enter() sets and leave() clears.
// ==========================================================

#include "../include/app.h"

static void appEnter(void) {

  // Live view: a frame seen here must never land in a record slot.
  captureEnabled = false;

  radioEnterOokRx();
}

static void appLeave(void) {

  radioIdle();

  // Leaving a live screen restores the default, as the legacy page dispatch did.
  captureEnabled = true;
}

static void appDraw(void) {

  drawMonitorPage();
}

static const hl_caps_t appCaps = {
  0,
  0,
  0,   // the work happens in scanRawBuffer(), not in loop()
  0
};

extern const hl_app_t hl_app_monitor;

const hl_app_t hl_app_monitor = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "subghz.monitor",
  "Signal Monitor",
  &appCaps,
  appEnter,
  appLeave,
  nullptr,
  nullptr,   // every key is ignored, BACK unwinds through the loader
  appDraw,
  HL_RADIO_SUBGHZ,
  0,
  { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
};