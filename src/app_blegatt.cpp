// ==========================================================
// GATT explorer, as an application.
//
// The only Bluetooth screen that connects. The device list is the scan table;
// OK stops the scan, connects, copies the service and characteristic tree into
// a flat list, disconnects and resumes scanning. The connection is a tool for
// taking the snapshot, not a mode the board stays in.
//
// The connect runs in loop(), after a CONNECTING frame has already been drawn:
// BLEClient::connect() blocks for up to five seconds, and a frozen last frame
// is much easier to understand than a frozen menu.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_BT

enum {
  VIEW_LIST = 0,
  VIEW_CONNECTING = 1,
  VIEW_RESULT = 2
};

static uint8_t s_view = VIEW_LIST;

static int s_index = 0;
static int s_top = 0;

static int s_resIndex = 0;
static int s_resTop = 0;

static uint8_t s_addr[6] = {0, 0, 0, 0, 0, 0};
static uint8_t s_addrType = 0;
static bool    s_addrSet = false;

static bool s_pending = false;
static bool s_connectOk = false;

// ----------------------------------------------------------
// Drawing
// ----------------------------------------------------------

static void keepDeviceCursor(int count) {

  if (s_index >= count) {
    s_index = count - 1;
  }

  if (s_index < 0) {
    s_index = 0;
  }

  if (s_top > s_index) {
    s_top = s_index;
  }

  if (s_top < s_index - 2) {
    s_top = s_index - 2;
  }

  if (s_top > count - 3) {
    s_top = count - 3;
  }

  if (s_top < 0) {
    s_top = 0;
  }
}

static void keepResultCursor(int count) {

  if (s_resIndex >= count) {
    s_resIndex = count - 1;
  }

  if (s_resIndex < 0) {
    s_resIndex = 0;
  }

  if (s_resTop > s_resIndex) {
    s_resTop = s_resIndex;
  }

  if (s_resTop < s_resIndex - 2) {
    s_resTop = s_resIndex - 2;
  }

  if (s_resTop > count - 3) {
    s_resTop = count - 3;
  }

  if (s_resTop < 0) {
    s_resTop = 0;
  }
}

static void drawList() {

  char buf[26];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "GATT");

  snprintf(buf, sizeof(buf), "%d", gattDeviceCount());

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  int count = gattDeviceCount();

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, "NO CONNECTABLE DEVICE");
    display.drawStr(3, 44, "WAITING FOR ADVERTS");
    display.drawStr(3, 58, "BACK = LEAVE");

    display.sendBuffer();

    return;
  }

  keepDeviceCursor(count);

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < 3; row++) {

    int idx = s_top + row;

    if (idx >= count) {
      break;
    }

    const BleDevice* d = gattDeviceAt(idx);

    if (d == nullptr) {
      break;
    }

    int y = 24 + row * 14;

    if (idx == s_index) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    if (d->name[0] != 0) {
      snprintf(buf, sizeof(buf), "%.13s", d->name);
    }

    else {
      snprintf(buf, sizeof(buf), "%02X:%02X:%02X",
               d->addr[3], d->addr[4], d->addr[5]);
    }

    display.drawStr(6, y, buf);

    snprintf(buf, sizeof(buf), "%d", d->rssi);

    display.drawStr(124 - display.getStrWidth(buf), y, buf);

    display.setDrawColor(1);
  }

  if (s_top > 0) {
    display.drawStr(110, 63, "^");
  }

  if (s_top + 3 < count) {
    display.drawStr(120, 63, "v");
  }

  display.sendBuffer();
}

static void drawConnecting() {

  char buf[26];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "GATT");

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 30, "CONNECTING...");

  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           s_addr[0], s_addr[1], s_addr[2],
           s_addr[3], s_addr[4], s_addr[5]);

  display.drawStr(3, 44, buf);

  display.drawStr(3, 58, "UP TO 5 SECONDS");

  display.sendBuffer();
}

static void drawResult() {

  char buf[26];
  char props[8];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "GATT");

  snprintf(buf, sizeof(buf), "%d", gattItemCount());

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  int count = gattItemCount();

  if (count == 0) {

    display.drawStr(3, 30, s_connectOk ? "CONNECTED" : "CONNECT FAILED");
    display.drawStr(3, 44, s_connectOk ? "NO SERVICES" : "CHECK THE DEVICE");
    display.drawStr(3, 58, "BACK = DEVICES");

    display.sendBuffer();

    return;
  }

  keepResultCursor(count);

  for (int row = 0; row < 3; row++) {

    int idx = s_resTop + row;

    if (idx >= count) {
      break;
    }

    const GattItem* it = gattItemAt(idx);

    if (it == nullptr) {
      break;
    }

    int y = 24 + row * 14;

    if (idx == s_resIndex) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    if (it->isService) {

      snprintf(buf, sizeof(buf), "S %s", it->uuid);

      display.drawStr(6, y, buf);
    }

    else {

      snprintf(buf, sizeof(buf), " C %s", it->uuid);

      display.drawStr(6, y, buf);

      gattPropsText(it->props, props, sizeof(props));

      display.drawStr(124 - display.getStrWidth(props), y, props);
    }

    display.setDrawColor(1);
  }

  if (s_resTop > 0) {
    display.drawStr(110, 63, "^");
  }

  if (s_resTop + 3 < count) {
    display.drawStr(120, 63, "v");
  }

  display.sendBuffer();
}

static void appDraw() {

  if (s_view == VIEW_CONNECTING) {
    drawConnecting();
  }

  else if (s_view == VIEW_RESULT) {
    drawResult();
  }

  else {
    drawList();
  }
}

// ----------------------------------------------------------
// Lifecycle
// ----------------------------------------------------------

static void appEnter() {

  radioIdle();
  btClassicLeave();

  gattEnter();

  s_view = VIEW_LIST;
  s_index = 0;
  s_top = 0;
  s_resIndex = 0;
  s_resTop = 0;
  s_pending = false;
  s_addrSet = false;
}

static void appLeave() {

  gattLeave();
}

static void appLoop() {

  gattPoll();

  if (!s_pending) {
    return;
  }

  s_pending = false;

  s_connectOk = gattConnect(s_addr, s_addrType);

  s_resIndex = 0;
  s_resTop = 0;
  s_view = VIEW_RESULT;
}

static void startConnect(const uint8_t* addr, uint8_t addrType) {

  memcpy(s_addr, addr, 6);

  s_addrType = addrType;
  s_addrSet = true;

  s_view = VIEW_CONNECTING;
  s_pending = true;

  // Draw before loop() blocks in connect(), otherwise the panel keeps showing
  // the previous frame for the whole five-second timeout.
  drawConnecting();
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_CONNECTING) {
    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_RESULT) {

    int count = gattItemCount();

    if (key == HL_KEY_UP && count > 0) {

      s_resIndex = (s_resIndex + count - 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN && count > 0) {

      s_resIndex = (s_resIndex + 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK && s_addrSet) {

      startConnect(s_addr, s_addrType);

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_LIST;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  // VIEW_LIST
  int count = gattDeviceCount();

  if (key == HL_KEY_UP && count > 0) {

    s_index = (s_index + count - 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_DOWN && count > 0) {

    s_index = (s_index + 1) % count;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_OK && count > 0) {

    const BleDevice* d = gattDeviceAt(s_index);

    if (d != nullptr) {
      startConnect(d->addr, d->addrType);
    }

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_blegatt;

const hl_app_t hl_app_blegatt = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.gatt",
  "GATT Explorer",
  &appCaps,
  appEnter,
  appLeave,
  appLoop,
  appKey,
  appDraw,
  HL_RADIO_BT,
  0,
  { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
};

#endif   // HL_ENABLE_BT
