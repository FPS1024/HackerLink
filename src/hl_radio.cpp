#include "../include/app.h"

// ==========================================================
// Radio activity: one question, answered by the modules that own the front
// ends. Nothing is cached: the answer is a handful of flag reads, and a cache
// would be one more piece of state to invalidate when a page is left.
//
// Adding a radio means adding one clause here. IR and NFC are already in the
// enum so their ids never have to be renumbered; they report nothing until a
// module exists.
// ==========================================================

uint32_t hlRadioActiveMask(void) {

  uint32_t mask = 0;

  if (wifiScanRunning() ||
      apInfoRunning() ||
      cmRunning() ||
      waRunning() ||
      probeRunning() ||
      watchRunning() ||
      apRunning()) {

    mask |= HL_RADIO_ID_BIT(HL_RADIO_ID_WIFI);
  }

#if HL_ENABLE_BT
  if (bleScanRunning() || bleAdvRunning() ||
      btClassicRunning() || gattBusy()) {
    mask |= HL_RADIO_ID_BIT(HL_RADIO_ID_BT);
  }
#endif

  // The CC1101 is initialized into packet RX at boot and stays there while the
  // menu is up, so radioMode alone would light the sub-GHz LED forever. The
  // meaningful question is whether a sub-GHz page or app owns it. rawArmed and
  // the OOK modes cover capture and transmit, where the radio is definitely
  // working even if the page value has not caught up yet.
  bool subghz = rawArmed ||
                radioMode == RMODE_OOK_RX ||
                radioMode == RMODE_OOK_TX ||
                currentPage == OOK_RX_PAGE ||
                currentPage == LISTENING_PAGE ||
                currentPage == TRANSMIT_PAGE;

  if (!subghz && hlAppActive()) {

    const hl_app_t* app = hlAppCurrent();

    subghz = app != nullptr && (app->radio & HL_RADIO_SUBGHZ) != 0;
  }

  if (subghz) {
    mask |= HL_RADIO_ID_BIT(HL_RADIO_ID_SUBGHZ);
  }

  // IR (4) and NFC (5): reserved. A future module adds its predicate here.

  return mask;
}

uint8_t hlRadioActiveId(void) {

  uint32_t mask = hlRadioActiveMask();

  if (mask == 0) {
    return HL_RADIO_ID_NONE;
  }

  for (uint8_t id = 1; id < HL_RADIO_ID_COUNT; id++) {

    if ((mask & HL_RADIO_ID_BIT(id)) != 0) {
      return id;
    }
  }

  return HL_RADIO_ID_NONE;
}

bool hlRadioActive(uint8_t id) {

  if (id == 0 || id >= HL_RADIO_ID_COUNT) {
    return false;
  }

  return (hlRadioActiveMask() & HL_RADIO_ID_BIT(id)) != 0;
}

bool hlRadioConflict(void) {

  uint32_t mask = hlRadioActiveMask();

  // More than one bit set: subtracting one clears the lowest set bit, so the
  // result is non-zero exactly when a second radio is also active.
  return (mask & (mask - 1)) != 0;
}

const char* hlRadioIdText(uint8_t id) {

  switch (id) {

    case HL_RADIO_ID_WIFI:   return "WIFI";
    case HL_RADIO_ID_BT:     return "BT";
    case HL_RADIO_ID_SUBGHZ: return "SUBGHZ";
    case HL_RADIO_ID_IR:     return "IR";
    case HL_RADIO_ID_NFC:    return "NFC";
    default:                 return "NONE";
  }
}
