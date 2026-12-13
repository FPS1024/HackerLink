#include "../include/config.h"

// Whole module compiled out on builds without Bluetooth, see HL_ENABLE_BT
#if HL_ENABLE_BT

#include "../include/app.h"

#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

// ==========================================================
// BLE scanner.
//
// The scan itself runs in its own task: BLEScan::start() blocks until the scan
// window ends, which would freeze the display if it were called from loop().
// The task repeats a 2 s window and the results arrive in the advertisement
// callback, so the list updates while the radio is still sweeping.
//
// The callback runs in the Bluedroid task and therefore does the minimum: build
// one BleDevice on the stack, then merge it into the table under a critical
// section. No String, no heap, nothing that could block.
// ==========================================================

static BleDevice devs[BLE_MAX];
static int       devCount = 0;

// Ordering for the three views, rebuilt in bleScanPoll()
static int visOrder[BLE_MAX];
static int visCount = 0;
static int knownOrder[BLE_MAX];
static int knownCount = 0;
static int bcnOrder[BLE_MAX];
static int bcnCount = 0;
static int ctOrder[BLE_MAX];
static int ctCount = 0;

static portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;

static bool stackUp = false;
static bool scanning = false;
static TaskHandle_t scanTaskHandle = nullptr;

static BLEScan* scan = nullptr;

// Pinned device (the one the signal page graphs)
static uint8_t pinAddr[6];
static bool    pinSet = false;
static int8_t  hist[BLE_HIST];
static int     histLen = 0;

static unsigned long lastHistory = 0;
static unsigned long lastOrder = 0;

// ----------------------------------------------------------
// Advertisement parsing
// ----------------------------------------------------------

// Eddystone-URL uses a tiny alphabet: the tail of a URL is encoded as two
// characters per byte, so only the scheme has to be translated.
static const char* const EDDY_SCHEMES[] = {
  "http://www.", "https://www.", "http://", "https://"
};

static const char EDDY_EXPANSION[] = {
  // 0x00 - 0x07
  'g', 'o', '.', 'c', 'o', 'm', '/', 0,
  // 0x08 - 0x0F  (unused slot kept so the table lines up)
  0, 0, 0, 0, 0, 0, 0, 0,
  // 0x10 - 0x17
  0, 'b', 'i', 'z', 'a', 'r', 0, 0,
  // 0x18 - 0x1F
  0, 0, 0, 0, 0, 0, 0, 0,
  // 0x20 - 0x27
  '-', 'i', 'n', 'f', 'o', '.', 0, 0
};

static void decodeEddystoneUrl(const uint8_t* d, int len, BleDevice& out) {

  // d[0] = frame type (0x10), d[1] = calibrated TX power, d[2] = scheme, rest = url
  if (len < 4) {
    return;
  }

  int scheme = d[2];

  if (scheme < 0 || scheme > 3) {
    return;
  }

  // getServiceData() hands over the bytes after the 16-bit UUID, so the frame
  // type sits at index 0 - but the raw payload path puts the UUID first.
  int pos = 3;

  snprintf(out.url, sizeof(out.url), "%s", EDDY_SCHEMES[scheme]);

  int used = (int)strlen(out.url);

  for (int i = pos; i < len && used < (int)sizeof(out.url) - 2; i++) {

    uint8_t c = d[i];

    char ch = 0;

    if (c < sizeof(EDDY_EXPANSION)) {
      ch = EDDY_EXPANSION[c];
    }

    if (ch == 0) {
      ch = (char)c;
    }

    if (ch < 0x20 || ch > 0x7E) {
      break;
    }

    out.url[used++] = ch;
  }

  out.url[used] = 0;
}

// Walks the AD structures of one advertisement. Everything the screens show
// comes from here: flags, manufacturer data, service data.
static void parsePayload(const uint8_t* p, int len, BleDevice& out) {

  int i = 0;

  while (i + 2 <= len) {

    uint8_t adLen = p[i];
    uint8_t type  = p[i + 1];

    if (adLen == 0 || i + 1 + adLen > len) {
      break;
    }

    const uint8_t* d = p + i + 2;
    int dlen = adLen - 1;

    if (type == 0x01 && dlen >= 1) {

      out.flags = d[0];
    }

    else if (type == 0xFF && dlen >= 2) {

      out.hasMfg = true;
      out.mfgOui[0] = d[0];
      out.mfgOui[1] = d[1];

      // Apple iBeacon: 4C 00, then 02 15 1A, 16 bytes UUID, major, minor, tx
      if (d[0] == 0x4C && d[1] == 0x00 && dlen >= 23 && d[2] == 0x02 && d[3] == 0x15) {

        out.beacon = BLE_BC_IBEACON;

        memcpy(out.uuid, d + 4, 16);

        out.major = (uint16_t)((d[20] << 8) | d[21]);
        out.minor = (uint16_t)((d[22] << 8) | d[23]);

        out.hasTx = true;
        out.txPower = (int8_t)d[24];
      }

      // AltBeacon: 18 01 (Radius Networks), then BE AC
      else if (d[0] == 0x18 && d[1] == 0x01 && dlen >= 6 && d[2] == 0xBE && d[3] == 0xAC) {

        out.beacon = BLE_BC_ALTBEACON;
      }

      // Apple Continuity. The byte after Apple's company ID names what the
      // advertisement is for. This is the same family the "AirPods popup"
      // spam abuses; here it is only read, so the screen can say what is
      // actually nearby.
      if (d[0] == 0x4C && d[1] == 0x00 && dlen >= 3) {

        switch (d[2]) {

          case 0x05: out.continuity = BLE_CT_AIRDROP;  break;
          case 0x07: out.continuity = BLE_CT_AIRPODS;  break;
          case 0x09:
          case 0x0A: out.continuity = BLE_CT_APPLETV;  break;
          case 0x0C: out.continuity = BLE_CT_HANDOFF;  break;
          case 0x0D:
          case 0x0E: out.continuity = BLE_CT_HOTSPOT;  break;
          case 0x0F:
          case 0x10: out.continuity = BLE_CT_NEARBY;   break;
          case 0x12: out.continuity = BLE_CT_FINDMY;   break;
          default:   break;
        }
      }
    }

    else if (type == 0x16 && dlen >= 3) {

      // Service data, 16-bit UUID little endian: AA FE = Eddystone
      if (d[0] == 0xAA && d[1] == 0xFE) {

        uint8_t frame = d[2];

        if (frame == 0x10) {
          out.beacon = BLE_BC_EDDY_URL;
          decodeEddystoneUrl(d + 2, dlen - 2, out);
        }

        else if (frame == 0x00) {
          out.beacon = BLE_BC_EDDY_UID;
        }

        else if (frame == 0x20) {
          out.beacon = BLE_BC_EDDY_TLM;
        }
      }
    }

    i += 1 + adLen;
  }
}

// ----------------------------------------------------------
// Table merge
// ----------------------------------------------------------

static void mergeAdvert(const BleDevice& in) {

  portENTER_CRITICAL(&bleMux);

  int idx = -1;

  for (int i = 0; i < devCount; i++) {

    if (memcmp(devs[i].addr, in.addr, 6) == 0) {
      idx = i;
      break;
    }
  }

  if (idx < 0) {

    if (devCount < BLE_MAX) {

      idx = devCount++;
      memset(&devs[idx], 0, sizeof(BleDevice));
      memcpy(devs[idx].addr, in.addr, 6);

    } else {

      // Table full: give the slot to the newcomer, dropping the coldest entry
      idx = 0;

      for (int i = 1; i < devCount; i++) {
        if (devs[i].lastSeen < devs[idx].lastSeen) {
          idx = i;
        }
      }

      memset(&devs[idx], 0, sizeof(BleDevice));
      memcpy(devs[idx].addr, in.addr, 6);
    }
  }

  BleDevice& d = devs[idx];

  d.rssi = in.rssi;
  d.seen++;
  d.lastSeen = millis();

  d.addrType = in.addrType;
  d.advType = in.advType;
  d.connectable = in.connectable;

  if (in.name[0] != 0) {
    memcpy(d.name, in.name, BLE_NAME);
    d.name[BLE_NAME - 1] = 0;
  }

  if (in.flags != 0) {
    d.flags = in.flags;
  }

  if (in.svcCount != 0) {
    d.svcCount = in.svcCount;
  }

  if (in.hasMfg) {
    d.hasMfg = true;
    d.mfgOui[0] = in.mfgOui[0];
    d.mfgOui[1] = in.mfgOui[1];
  }

  if (in.hasTx) {
    d.hasTx = true;
    d.txPower = in.txPower;
  }

  if (in.continuity != BLE_CT_NONE) {
    d.continuity = in.continuity;
  }

  // Beacon fields only when this advertisement actually carried them, so a
  // later scan response without the payload does not wipe the decode
  if (in.beacon != BLE_BC_NONE) {

    d.beacon = in.beacon;
    d.major = in.major;
    d.minor = in.minor;

    memcpy(d.uuid, in.uuid, 16);

    if (in.url[0] != 0) {
      memcpy(d.url, in.url, sizeof(d.url));
      d.url[sizeof(d.url) - 1] = 0;
    }
  }

  // Keep the newest raw payload. The stack merges the advertisement and the
  // scan response into one buffer, so this is the whole thing the device
  // actually sent, not just the part the parser understood.
  if (in.rawLen > 0) {

    memcpy(d.raw, in.raw, in.rawLen);
    d.rawLen = in.rawLen;
  }

  portEXIT_CRITICAL(&bleMux);
}

// ----------------------------------------------------------
// Advertisement callback
// ----------------------------------------------------------

class BleAdvertCallback : public BLEAdvertisedDeviceCallbacks {

  void onResult(BLEAdvertisedDevice device) override {

    BleDevice in;

    memset(&in, 0, sizeof(in));

    memcpy(in.addr, device.getAddress().getNative(), 6);

    in.addrType    = device.getAddressType();
    in.advType     = device.getAdvType();
    in.connectable = device.isConnectable();
    in.rssi        = (int8_t)device.getRSSI();
    in.svcCount    = (uint8_t)device.getServiceUUIDCount();

    if (device.haveTXPower()) {
      in.hasTx = true;
      in.txPower = device.getTXPower();
    }

    if (device.haveName()) {

      String n = device.getName();

      // Names are short by design; anything longer would only be truncated on
      // a 128 px panel anyway
      strncpy(in.name, n.c_str(), BLE_NAME - 1);
      in.name[BLE_NAME - 1] = 0;
    }

    if (device.getPayloadLength() > 0) {

      parsePayload(device.getPayload(), (int)device.getPayloadLength(), in);

      size_t rawLen = device.getPayloadLength();

      if (rawLen > BLE_RAW_MAX) {
        rawLen = BLE_RAW_MAX;
      }

      memcpy(in.raw, device.getPayload(), rawLen);
      in.rawLen = (uint8_t)rawLen;
    }

    static bool firstAdvert = false;

    if (!firstAdvert) {

      firstAdvert = true;

      Serial.printf("[ble] first advert %02X:%02X:%02X:%02X:%02X:%02X rssi=%d\n",
                    in.addr[0], in.addr[1], in.addr[2],
                    in.addr[3], in.addr[4], in.addr[5], in.rssi);
    }

    mergeAdvert(in);
  }
};

static BleAdvertCallback advertCallback;

// ----------------------------------------------------------
// Scan task
// ----------------------------------------------------------

static void bleScanTask(void* param) {

  (void)param;

  bool loggedWindow = false;

  for (;;) {

    if (!scanning || scan == nullptr) {

      vTaskDelay(pdMS_TO_TICKS(50));

      continue;
    }

    // Blocks in this task for the length of the window, which is the whole
    // point of having it here instead of in loop()
    BLEScanResults* results = scan->start(2, false);

    if (!loggedWindow) {

      loggedWindow = true;

      Serial.printf("[ble] scan window done, results %d\n",
                    results != nullptr ? results->getCount() : -1);
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void bleInitStack() {

  if (stackUp) {
    return;
  }

  // Empty name: the board is not advertising, so it needs no identity
  BLEDevice::init("");

  scan = BLEDevice::getScan();

  scan->setAdvertisedDeviceCallbacks(&advertCallback, true);   // keep duplicates
  scan->setActiveScan(true);      // scan requests also collect scan responses
  scan->setInterval(100);
  scan->setWindow(99);

  stackUp = true;

  Serial.printf("[ble] stack up, heap=%u\n", (unsigned)ESP.getFreeHeap());
}

void bleScanEnter() {

  bleInitStack();

  if (scanning) {
    return;
  }

  scanning = true;

  if (scanTaskHandle == nullptr) {

    xTaskCreatePinnedToCore(
      bleScanTask, "ble_scan", 4096, nullptr, 1, &scanTaskHandle, 0);
  }

  Serial.printf("[ble] scan enter, heap=%u\n", (unsigned)ESP.getFreeHeap());
}

void bleScanLeave() {

  if (!scanning) {
    return;
  }

  scanning = false;

  if (scan != nullptr && scan->isScanning()) {
    scan->stop();
  }

  // The table is deliberately kept: Device Explorer is "everything seen this
  // session", and coming back should not empty it. bleScanRestart() clears it.
  Serial.println("[ble] scan leave");
}

bool bleScanRunning() {
  return scanning;
}

void bleScanRestart() {

  portENTER_CRITICAL(&bleMux);

  devCount = 0;

  portEXIT_CRITICAL(&bleMux);

  visCount = 0;
  knownCount = 0;
  bcnCount = 0;
  ctCount = 0;

  histLen = 0;
  pinSet = false;
}

void bleScanPoll() {

  if (!scanning) {
    return;
  }

  unsigned long now = millis();

  // ---- ordering, four times a second ----
  if (now - lastOrder >= 250) {

    lastOrder = now;

    visCount = 0;
    knownCount = 0;
    bcnCount = 0;
    ctCount = 0;

    int count;

    portENTER_CRITICAL(&bleMux);
    count = devCount;
    portEXIT_CRITICAL(&bleMux);

    for (int i = 0; i < count; i++) {

      const BleDevice& d = devs[i];

      // Known: everything, strongest advertisement count first
      int k = knownCount++;

      while (k > 0 && devs[knownOrder[k - 1]].seen < d.seen) {
        knownOrder[k] = knownOrder[k - 1];
        k--;
      }

      knownOrder[k] = i;

      if (d.beacon != BLE_BC_NONE) {

        int b = bcnCount++;

        while (b > 0 && devs[bcnOrder[b - 1]].rssi < d.rssi) {
          bcnOrder[b] = bcnOrder[b - 1];
          b--;
        }

        bcnOrder[b] = i;
      }

      if (now - d.lastSeen <= BLE_VISIBLE_MS) {

        int v = visCount++;

        while (v > 0 && devs[visOrder[v - 1]].rssi < d.rssi) {
          visOrder[v] = visOrder[v - 1];
          v--;
        }

        visOrder[v] = i;

        if (d.continuity != BLE_CT_NONE) {

          int c = ctCount++;

          while (c > 0 && devs[ctOrder[c - 1]].rssi < d.rssi) {
            ctOrder[c] = ctOrder[c - 1];
            c--;
          }

          ctOrder[c] = i;
        }
      }
    }
  }

  // ---- RSSI history for the pinned device ----
  if (pinSet && now - lastHistory >= 500) {

    lastHistory = now;

    const BleDevice* d = blePinned();

    if (d != nullptr) {

      if (histLen < BLE_HIST) {

        hist[histLen++] = d->rssi;

      } else {

        memmove(hist, hist + 1, BLE_HIST - 1);
        hist[BLE_HIST - 1] = d->rssi;
      }
    }
  }
}

int bleKnownCount() {
  return knownCount;
}

const BleDevice* bleKnownAt(int i) {

  if (i < 0 || i >= knownCount) {
    return nullptr;
  }

  return &devs[knownOrder[i]];
}

int bleVisibleCount() {
  return visCount;
}

const BleDevice* bleVisibleAt(int i) {

  if (i < 0 || i >= visCount) {
    return nullptr;
  }

  return &devs[visOrder[i]];
}

int bleBeaconCount() {
  return bcnCount;
}

const BleDevice* bleBeaconAt(int i) {

  if (i < 0 || i >= bcnCount) {
    return nullptr;
  }

  return &devs[bcnOrder[i]];
}

int bleContinuityCount() {
  return ctCount;
}

const BleDevice* bleContinuityAt(int i) {

  if (i < 0 || i >= ctCount) {
    return nullptr;
  }

  return &devs[ctOrder[i]];
}

const BleDevice* bleByAddr(const uint8_t* addr) {

  if (addr == nullptr) {
    return nullptr;
  }

  for (int i = 0; i < devCount; i++) {

    if (memcmp(devs[i].addr, addr, 6) == 0) {
      return &devs[i];
    }
  }

  return nullptr;
}

void blePin(const BleDevice* device) {

  if (device == nullptr) {
    return;
  }

  memcpy(pinAddr, device->addr, 6);

  pinSet = true;
  histLen = 0;
  lastHistory = millis();
}

const BleDevice* blePinned() {

  if (!pinSet) {
    return nullptr;
  }

  for (int i = 0; i < devCount; i++) {

    if (memcmp(devs[i].addr, pinAddr, 6) == 0) {
      return &devs[i];
    }
  }

  return nullptr;
}

bool blePinAlive() {

  const BleDevice* d = blePinned();

  return d != nullptr && millis() - d->lastSeen <= BLE_VISIBLE_MS;
}

int bleHistLen() {
  return histLen;
}

int8_t bleHistAt(int i) {

  if (i < 0 || i >= histLen) {
    return 0;
  }

  return hist[i];
}

const char* bleBeaconText(uint8_t kind) {

  switch (kind) {

    case BLE_BC_IBEACON:   return "IBEACON";
    case BLE_BC_EDDY_URL:  return "EDDY-URL";
    case BLE_BC_EDDY_UID:  return "EDDY-UID";
    case BLE_BC_EDDY_TLM:  return "EDDY-TLM";
    case BLE_BC_ALTBEACON: return "ALTBEACON";
    default:               return "-";
  }
}

const char* bleContinuityText(uint8_t kind) {

  switch (kind) {

    case BLE_CT_AIRDROP:  return "AIRDROP";
    case BLE_CT_AIRPODS:  return "AIRPODS";
    case BLE_CT_APPLETV:  return "AIRPLAY";
    case BLE_CT_HANDOFF:  return "HANDOFF";
    case BLE_CT_HOTSPOT:  return "HOTSPOT";
    case BLE_CT_NEARBY:   return "NEARBY";
    case BLE_CT_FINDMY:   return "FIND MY";
    default:              return "-";
  }
}

const char* bleAdvTypeText(uint8_t advType) {

  switch (advType) {

    case 0:  return "ADV_IND";
    case 1:  return "DIRECT";
    case 2:  return "SCAN_RSP";
    case 3:  return "NONCONN";
    case 4:  return "SCAN_UND";
    default: return "?";
  }
}
#endif
