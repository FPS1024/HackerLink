#include "../include/app.h"

#if HL_ENABLE_BT

#include <BLEDevice.h>
#include <BLEAdvertising.h>

// ==========================================================
// BLE raw advertiser.
//
// The payload from the caller already contains the complete AD structure
// (length, 0xFF, company ID, Continuity type, model ID, battery bytes). We do
// not add flags or a name: a 31-byte legacy advertisement has no room, and the
// AppleJuice reference produces the popup with exactly this single structure.
// ==========================================================

static bool advRunning = false;

bool bleAdvStart(const uint8_t* data, size_t len) {

  if (data == nullptr || len == 0 || len > 31) {
    return false;
  }

  // The scan task owns the controller while it runs. Stop it and give it a
  // moment to leave BLEScan::start() before asking for an advertising handle.
  bleScanLeave();

  delay(50);

  bleInitStack();

  BLEAdvertising* adv = BLEDevice::getAdvertising();

  if (adv == nullptr) {

    Serial.println("[adv] no advertising object");
    return false;
  }

  if (advRunning) {

    adv->stop();
    advRunning = false;
  }

  BLEAdvertisementData advData;

  advData.addData((char*)data, len);

  adv->setAdvertisementType(ADV_TYPE_NONCONN_IND);

  if (!adv->setAdvertisementData(advData)) {

    Serial.println("[adv] setAdvertisementData failed");
    return false;
  }

  bool ok = adv->start();

  advRunning = ok;

  Serial.printf("[adv] start %s, %u bytes\n",
                ok ? "ok" : "FAILED", (unsigned)len);

  return ok;
}

void bleAdvStop() {

  if (!advRunning) {
    return;
  }

  BLEAdvertising* adv = BLEDevice::getAdvertising();

  if (adv != nullptr) {
    adv->stop();
  }

  advRunning = false;

  Serial.println("[adv] stop");
}

bool bleAdvRunning() {
  return advRunning;
}

#endif   // HL_ENABLE_BT
