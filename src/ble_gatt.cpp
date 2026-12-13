#include "../include/app.h"

#if HL_ENABLE_BT

#include <BLEDevice.h>
#include <BLEClient.h>
#include <BLERemoteService.h>
#include <BLERemoteCharacteristic.h>

// ==========================================================
// GATT enumeration.
//
// The scan task and the GATT client cannot use the controller at the same
// time, so gattConnect() stops the scan first and restarts it after the
// snapshot. The connection is deliberately short lived: enumerate, copy what
// the screen can show, disconnect. There is no value in holding a link open
// just to look at a service list.
// ==========================================================

static const uint32_t GATT_CONNECT_TIMEOUT_MS = 5000;
static const int      GATT_MAX_SERVICES      = 8;

static GattItem items[GATT_MAX_ITEMS];
static int itemCount = 0;

static int devOrder[BLE_MAX];
static int devCount = 0;

static unsigned long lastDevices = 0;

static BLEClient* client = nullptr;

// True from the moment the scan stops until the connection is closed again.
// The scan is what usually keeps the BT LED lit; during enumeration there is
// no scan, so the activity ABI has to know about this window explicitly.
static volatile bool busy = false;

bool gattBusy() {
  return busy;
}

// Every exit from gattConnect() goes through here: drop the busy flag, hand
// the controller back to the scan and let the LEDs catch up.
static bool gattFinish(bool ok) {

  busy = false;

  bleScanEnter();

  hlLedPoll();

  return ok;
}

// ----------------------------------------------------------
// UUID formatting
// ----------------------------------------------------------

// A 16-bit UUID comes back as "0000180d-0000-1000-8000-00805f9b34fb". The
// meaningful part is the first 32-bit field, so the display form is 0x180d.
// A real 128-bit UUID has no such base and is shown by its first eight hex
// digits, which is enough to tell two of them apart on a 128 px panel.
static void uuidText(BLEUUID uuid, char* out, int len) {

  String s = uuid.toString();

  if (s.endsWith("-0000-1000-8000-00805f9b34fb")) {

    if (uuid.bitSize() <= 16) {
      snprintf(out, len, "0x%.4s", s.c_str() + 4);
    }

    else {
      snprintf(out, len, "0x%.8s", s.c_str());
    }
  }

  else {
    snprintf(out, len, "%.8s", s.c_str());
  }
}

static void addItem(BLEUUID uuid, bool service, uint8_t props) {

  if (itemCount >= GATT_MAX_ITEMS) {
    return;
  }

  GattItem& it = items[itemCount++];

  memset(&it, 0, sizeof(it));

  uuidText(uuid, it.uuid, sizeof(it.uuid));

  it.isService = service;
  it.props = props;
}

// ----------------------------------------------------------
// Device list
// ----------------------------------------------------------

static void rebuildDevices() {

  devCount = 0;

  int n = bleVisibleCount();

  for (int i = 0; i < n && devCount < BLE_MAX; i++) {

    const BleDevice* d = bleVisibleAt(i);

    if (d == nullptr || !d->connectable) {
      continue;
    }

    devOrder[devCount++] = i;
  }
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void gattEnter() {

  bleScanEnter();

  gattClearItems();

  devCount = 0;
  lastDevices = 0;
}

void gattLeave() {

  bleScanLeave();
}

void gattPoll() {

  unsigned long now = millis();

  if (now - lastDevices >= 250) {

    lastDevices = now;

    rebuildDevices();
  }
}

int gattDeviceCount() {
  return devCount;
}

const BleDevice* gattDeviceAt(int i) {

  if (i < 0 || i >= devCount) {
    return nullptr;
  }

  return bleVisibleAt(devOrder[i]);
}

bool gattConnect(const uint8_t* addr, uint8_t addrType) {

  if (addr == nullptr) {
    return false;
  }

  gattClearItems();

  // The controller is shared: an inquiry scan and a GATT connection cannot
  // overlap, and bleScanLeave() is written to return immediately when the
  // scan is already stopped.
  bleScanLeave();

  busy = true;

  // The connection itself is short, but it blocks loop(). Light the BT LED
  // before that happens, otherwise the panel shows CONNECTING while the LED
  // says the radio is idle.
  hlLedPoll();

  // The scan runs in its own task. stop() ends the window, but the task still
  // has to come out of BLEScan::start() before the controller is free for a
  // connection; this is the same settling time the classic page relies on.
  delay(50);

  if (client == nullptr) {

    client = BLEDevice::createClient();

    if (client == nullptr) {

      Serial.println("[gatt] no client (GATTC disabled?)");

      return gattFinish(false);
    }
  }

  uint8_t copy[6];

  memcpy(copy, addr, 6);

  BLEAddress address(copy, addrType);

  Serial.printf("[gatt] connecting to %02X:%02X:%02X:%02X:%02X:%02X type %u\n",
                copy[0], copy[1], copy[2], copy[3], copy[4], copy[5],
                (unsigned)addrType);

  bool connected = client->connect(address, addrType, GATT_CONNECT_TIMEOUT_MS);

  if (!connected) {

    Serial.println("[gatt] connect failed");

    return gattFinish(false);
  }

  Serial.println("[gatt] connected, enumerating");

  std::map<std::string, BLERemoteService*>* services = client->getServices();

  if (services != nullptr) {

    int serviceCount = 0;

    for (auto& pair : *services) {

      if (serviceCount >= GATT_MAX_SERVICES || itemCount >= GATT_MAX_ITEMS) {
        break;
      }

      BLERemoteService* svc = pair.second;

      if (svc == nullptr) {
        continue;
      }

      addItem(svc->getUUID(), true, 0);

      serviceCount++;

      std::map<std::string, BLERemoteCharacteristic*>* chars =
        svc->getCharacteristics();

      if (chars == nullptr) {
        continue;
      }

      for (auto& cpair : *chars) {

        if (itemCount >= GATT_MAX_ITEMS) {
          break;
        }

        BLERemoteCharacteristic* ch = cpair.second;

        if (ch == nullptr) {
          continue;
        }

        uint8_t props = 0;

        if (ch->canRead()) {
          props |= GATT_P_READ;
        }

        if (ch->canWriteNoResponse()) {
          props |= GATT_P_WRITE_NR;
        }

        if (ch->canWrite()) {
          props |= GATT_P_WRITE;
        }

        if (ch->canNotify()) {
          props |= GATT_P_NOTIFY;
        }

        if (ch->canIndicate()) {
          props |= GATT_P_INDICATE;
        }

        if (ch->canBroadcast()) {
          props |= GATT_P_BROADCAST;
        }

        addItem(ch->getUUID(), false, props);
      }
    }
  }

  client->disconnect();

  delay(50);

  Serial.printf("[gatt] %d items, disconnected\n", itemCount);

  // The scan is what feeds the device list, and the user is going back to it.
  return gattFinish(true);
}

void gattClearItems() {

  itemCount = 0;
}

int gattItemCount() {
  return itemCount;
}

const GattItem* gattItemAt(int i) {

  if (i < 0 || i >= itemCount) {
    return nullptr;
  }

  return &items[i];
}

const char* gattPropsText(uint8_t props, char* out, int len) {

  if (out == nullptr || len <= 0) {
    return "";
  }

  int pos = 0;

  struct PropChar {
    uint8_t flag;
    char    ch;
  };

  static const PropChar CHARS[] = {
    { GATT_P_READ,      'R' },
    { GATT_P_WRITE,     'W' },
    { GATT_P_WRITE_NR,  'w' },
    { GATT_P_NOTIFY,    'N' },
    { GATT_P_INDICATE,  'I' },
    { GATT_P_BROADCAST, 'B' }
  };

  for (unsigned i = 0; i < sizeof(CHARS) / sizeof(CHARS[0]); i++) {

    if ((props & CHARS[i].flag) != 0 && pos < len - 1) {

      out[pos++] = CHARS[i].ch;
    }
  }

  out[pos] = 0;

  return out;
}

#endif   // HL_ENABLE_BT
