// ==========================================================
// System Info, as an application.
//
// The render function is still drawSystemInfo() in ui.cpp - this file adds the
// lifecycle around it. That split is the point of the ABI: an app owns when its
// screen is live and what the keys do, while the drawing code stays wherever it
// already was, unchanged.
//
// No radio: this app reads flash geometry, chip revision and heap, all of which
// are already cached by sysInfoInit() during boot.
// ==========================================================

#include "../include/app.h"

static void appEnter(void) {

  // Always open on page one. The booklet is a reference, not a place to resume.
  sysInfoPage = 0;
}

static void appLeave(void) {

  // Nothing is running, nothing to stop.
}

static void appDraw(void) {

  drawSystemInfo();
}

// UP / DOWN flip pages; OK does the same as DOWN so one hand can read it.
static int8_t appKey(uint8_t key) {

  if (key == HL_KEY_UP) {

    sysInfoPage = (sysInfoPage + SYSINFO_PAGES - 1) % SYSINFO_PAGES;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_DOWN || key == HL_KEY_OK) {

    sysInfoPage = (sysInfoPage + 1) % SYSINFO_PAGES;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = {
  0,   // uses the 8 KB loop stack
  0,
  0,   // no per-frame work to measure
  0
};

extern const hl_app_t hl_app_sysinfo;

const hl_app_t hl_app_sysinfo = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "core.sysinfo",
  "System Info",
  &appCaps,
  appEnter,
  appLeave,
  nullptr,   // no loop work
  appKey,
  appDraw,
  HL_RADIO_NONE,
  0,
  { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
};