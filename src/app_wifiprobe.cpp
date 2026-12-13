// ==========================================================
// Client radar, as an application.
//
// One table of probe-request senders and two views: the strongest first, and
// the one that names what the client is looking for. The detail page keeps the
// address, never a pointer, for the same reason the BLE screens do: the table
// recycles slots, and a detail view that quietly describes a different device
// is worse than one that says GONE.
// ==========================================================

#include "../include/app.h"

enum {
  VIEW_LIST = 0,
  VIEW_DETAIL = 1
};

static uint8_t s_view = VIEW_LIST;
static int     s_index = 0;
static int     s_top = 0;
static uint8_t s_page = 0;
static uint8_t s_addr[6] = {0, 0, 0, 0, 0, 0};
static bool    s_set = false;

// ----------------------------------------------------------
// Drawing
// ----------------------------------------------------------

static void keepCursorVisible(int count) {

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

static void drawList() {

  char buf[28];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "CLIENT RADAR");

  snprintf(buf, sizeof(buf), "CH%d %d", probeChannel(), probeCount());

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  int count = probeCount();

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, "LISTENING FOR PROBES");
    display.drawStr(3, 44, "CHANNELS 1-13");
    display.drawStr(3, 58, "BACK = LEAVE");

    display.sendBuffer();

    return;
  }

  keepCursorVisible(count);

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < 3; row++) {

    int idx = s_top + row;

    if (idx >= count) {
      break;
    }

    const ProbeClient* c = probeAt(idx);

    if (c == nullptr) {
      break;
    }

    int y = 24 + row * 14;

    if (idx == s_index) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    const char* vendor = ouiRandomMac(c->addr) ? "RANDOM" : ouiVendor(c->addr);

    snprintf(buf, sizeof(buf), "%.6s %02X:%02X", vendor,
             c->addr[4], c->addr[5]);

    display.drawStr(6, y, buf);

    snprintf(buf, sizeof(buf), "%d", c->rssi);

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

static void drawDetail() {

  char buf[30];

  const ProbeClient* c = nullptr;

  if (s_set) {

    for (int i = 0; i < probeCount(); i++) {

      const ProbeClient* t = probeAt(i);

      if (t != nullptr && memcmp(t->addr, s_addr, 6) == 0) {
        c = t;
        break;
      }
    }
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "CLIENT");

  snprintf(buf, sizeof(buf), "%d/2", s_page + 1);

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (c == nullptr) {

    display.drawStr(3, 30, "CLIENT GONE");
    display.drawStr(3, 44, "BACK = LIST");

    display.sendBuffer();

    return;
  }

  if (s_page == 0) {

    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             c->addr[0], c->addr[1], c->addr[2],
             c->addr[3], c->addr[4], c->addr[5]);

    display.drawStr(3, 23, buf);

    const char* vendor = ouiRandomMac(c->addr) ? "RANDOM" : ouiVendor(c->addr);

    snprintf(buf, sizeof(buf), "%.12s  RSSI %d", vendor, c->rssi);

    display.drawStr(3, 33, buf);

    snprintf(buf, sizeof(buf), "CH %d  PROBES %u",
             c->channel, (unsigned)c->probes);

    display.drawStr(3, 43, buf);

    snprintf(buf, sizeof(buf), "SEEKS %d%s", c->ssidCount,
             c->wildcard ? " + ANY" : "");

    display.drawStr(3, 53, buf);

    if (c->ssidCount > 0) {
      snprintf(buf, sizeof(buf), "%.24s", c->ssids[0]);
    }

    else if (c->wildcard) {
      snprintf(buf, sizeof(buf), "(wildcard only)");
    }

    else {
      snprintf(buf, sizeof(buf), "-");
    }

    display.drawStr(3, 63, buf);
  }

  else {

    display.drawStr(3, 23, "SSIDS SOUGHT");

    int row = 0;

    for (int i = 1; i < c->ssidCount && row < 3; i++, row++) {

      snprintf(buf, sizeof(buf), "%.24s", c->ssids[i]);

      display.drawStr(3, 35 + row * 10, buf);
    }

    if (c->ssidCount <= 1 && !c->wildcard) {

      display.drawStr(3, 35, "(none, wildcard probes)");
    }

    if (c->wildcard) {
      display.drawStr(3, 63, "SENDS WILDCARD PROBES");
    }
  }

  display.sendBuffer();
}

static void appDraw() {

  if (s_view == VIEW_DETAIL) {
    drawDetail();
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
  apInfoStop();
  wifiScanLeave();
  cmLeave();
  waLeave();
  watchLeave();

  probeEnter();

  s_view = VIEW_LIST;
  s_index = 0;
  s_top = 0;
  s_page = 0;
  s_set = false;
}

static void appLeave() {

  probeLeave();
}

static void appLoop() {

  probePoll();
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_LIST) {

    int count = probeCount();

    if (key == HL_KEY_UP && count > 0) {

      s_index = (s_index + count - 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN && count > 0) {

      s_index = (s_index + 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK && count > 0) {

      const ProbeClient* c = probeAt(s_index);

      if (c != nullptr) {

        memcpy(s_addr, c->addr, 6);

        s_set = true;
        s_page = 0;
        s_view = VIEW_DETAIL;
      }

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  // DETAIL
  if (key == HL_KEY_UP || key == HL_KEY_DOWN) {

    s_page = (s_page + 1) % 2;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_BACK) {

    s_view = VIEW_LIST;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_wifiprobe;

const hl_app_t hl_app_wifiprobe = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "wifi.probe",
  "Client Radar",
  &appCaps,
  appEnter,
  appLeave,
  appLoop,
  appKey,
  appDraw,
  HL_RADIO_WIFI,
  0,
  { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }
};
