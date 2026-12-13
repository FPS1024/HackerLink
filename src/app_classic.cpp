// ==========================================================
// Classic inquiry, as an application.
//
// BR/EDR discovery, roughly ten seconds per pass. OK starts another pass, but
// only once the previous one has finished: the controller refuses a second
// inquiry, and pretending otherwise would just look like a dead button.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_BT

static void appEnter(void) {

  radioIdle();
  bleScanLeave();

  btClassicEnter();

  btIndex = 0;
  btTop = 0;
}

static void appLeave(void) {

  btClassicLeave();
}

static void appDraw(void) {

  drawBtClassicPage();
}

static int8_t appKey(uint8_t key) {

  int count = btClassicCount();

  if (key == HL_KEY_UP && count > 0) {

    btIndex = (btIndex + count - 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_DOWN && count > 0) {

    btIndex = (btIndex + 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_OK && !btClassicRunning()) {

    btClassicEnter();   // fresh pass, table cleared by the module

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_classic;

const hl_app_t hl_app_classic = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.classic",
  "Classic Scanner",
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