#include "../include/config.h"

// Whole module compiled out on builds without Bluetooth, see HL_ENABLE_BT
#if HL_ENABLE_BT

#include "../include/app.h"

#include <esp_gap_bt_api.h>
#include <esp_bt.h>

// ==========================================================
// Classic Bluetooth inquiry.
//
// The GAP callback runs in the Bluedroid task, so it copies properties into a
// fixed table and returns. The inquiry itself takes about 10 s; when it ends
// the state flips to idle and the page can start another one with OK.
//
// Address, name, class of device and RSSI is everything inquiry returns - no
// services, no vendor. Enough to answer "what is around me and what kind of
// thing is it", which is what this screen is for.
// ==========================================================

static const uint8_t BT_INQ_LEN = 0x08;   // units of 1.28 s, about 10 s

static BtDevice btDevs[BT_MAX];
static int      btCount = 0;

static bool inqRunning = false;
static bool registered = false;

static unsigned long startedAt = 0;

// ----------------------------------------------------------
// Property helpers
// ----------------------------------------------------------

static void addProp(const esp_bd_addr_t bda, esp_bt_gap_dev_prop_t* prop, int numProp) {

  BtDevice* slot = nullptr;

  // Look the device up first; a discovery result arrives several times, once
  // per property batch
  for (int i = 0; i < btCount; i++) {

    if (memcmp(btDevs[i].bda, bda, 6) == 0) {
      slot = &btDevs[i];
      break;
    }
  }

  if (slot == nullptr) {

    if (btCount >= BT_MAX) {
      return;
    }

    slot = &btDevs[btCount++];

    memset(slot, 0, sizeof(BtDevice));

    memcpy(slot->bda, bda, 6);

    slot->rssi = -127;
  }

  for (int i = 0; i < numProp; i++) {

    switch (prop[i].type) {

      case ESP_BT_GAP_DEV_PROP_BDNAME:
      {
        const char* name = (const char*)prop[i].val;

        int len = prop[i].len;

        // The name is not null terminated and can fill the whole field
        if (len > (int)sizeof(slot->name) - 1) {
          len = (int)sizeof(slot->name) - 1;
        }

        if (name != nullptr && len > 0) {

          memcpy(slot->name, name, len);
          slot->name[len] = 0;
        }

        break;
      }

      case ESP_BT_GAP_DEV_PROP_COD:
      {
        if (prop[i].val != nullptr) {
          slot->cod = *(uint32_t*)prop[i].val;
        }

        break;
      }

      case ESP_BT_GAP_DEV_PROP_RSSI:
      {
        if (prop[i].val != nullptr) {
          slot->rssi = *(int8_t*)prop[i].val;
        }

        break;
      }

      default:
        break;
    }
  }
}

// ----------------------------------------------------------
// GAP callback
// ----------------------------------------------------------

static void btGapCallback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param) {

  switch (event) {

    case ESP_BT_GAP_DISC_RES_EVT:
      addProp(param->disc_res.bda, param->disc_res.prop, param->disc_res.num_prop);
      break;

    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:

      if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) {
        inqRunning = false;
      }

      break;

    default:
      break;
  }
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void btClassicEnter() {

  // The Bluedroid stack has to be up before GAP can be used; the BLE module
  // owns that init, so ask it rather than starting a second controller
  bleInitStack();

  if (!registered) {

    esp_bt_gap_register_callback(btGapCallback);

    registered = true;
  }

  if (inqRunning) {
    return;
  }

  btCount = 0;
  memset(btDevs, 0, sizeof(btDevs));

  startedAt = millis();

  esp_err_t err = esp_bt_gap_start_discovery(
    ESP_BT_INQ_MODE_GENERAL_INQUIRY, BT_INQ_LEN, 0);

  inqRunning = (err == ESP_OK);

  Serial.printf("[BT] inquiry start: %s\n", esp_err_to_name(err));
}

void btClassicLeave() {

  if (inqRunning) {

    esp_bt_gap_cancel_discovery();

    inqRunning = false;
  }
}

void btClassicPoll() {

  if (!inqRunning) {
    return;
  }

  // The state event is the normal end; this is the belt and braces case where
  // the controller never reports back
  if (millis() - startedAt > (unsigned long)BT_INQ_LEN * 1280 + 2000) {

    esp_bt_gap_cancel_discovery();

    inqRunning = false;
  }
}

bool btClassicRunning() {
  return inqRunning;
}

int btClassicCount() {
  return btCount;
}

const BtDevice* btClassicAt(int i) {

  // Insertion sort by RSSI on read: twelve entries, called at most three times
  // per frame, and it keeps the table itself append-only
  static int order[BT_MAX];
  static int orderCount = 0;
  static unsigned long orderAt = 0;

  if (orderCount != btCount || millis() - orderAt > 500) {

    orderCount = 0;
    orderAt = millis();

    for (int k = 0; k < btCount; k++) {

      int pos = orderCount++;

      while (pos > 0 && btDevs[order[pos - 1]].rssi < btDevs[k].rssi) {
        order[pos] = order[pos - 1];
        pos--;
      }

      order[pos] = k;
    }
  }

  if (i < 0 || i >= orderCount) {
    return nullptr;
  }

  return &btDevs[order[i]];
}

// Class of device: the major class sits in bits 8..12
const char* btClassText(uint32_t cod) {

  switch ((cod >> 8) & 0x1F) {

    case 0x01: return "COMPUTER";
    case 0x02: return "PHONE";
    case 0x03: return "LAN";
    case 0x04: return "AUDIO";      // headset, speaker, car kit
    case 0x05: return "PERIPH";     // keyboard, mouse, gamepad
    case 0x06: return "IMAGING";    // printer, scanner, camera
    case 0x07: return "WEARABLE";
    case 0x08: return "TOY";
    case 0x09: return "HEALTH";
    default:   return "OTHER";
  }
}

const char* btAddrText(const uint8_t* bda, char* out) {

  snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
           bda[0], bda[1], bda[2], bda[3], bda[4], bda[5]);

  return out;
}
#endif
