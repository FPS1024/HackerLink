// ==========================================================
// Apple Nearby, as an application.
//
// The passive answer to "what is that popup about": Apple devices announce
// themselves with manufacturer ID 0x004C and a one-byte subtype, so a nearby
// AirPods case, Apple TV, AirDrop or Find My accessory can be named without
// ever transmitting anything. The board only listens.
//
// Pages: identity, then the raw advertisement in two halves. The subtype is
// shown next to the label because the same label covers several frames.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_BT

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

  char buf[24];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "APPLE NEARBY");

  snprintf(buf, sizeof(buf), "%d", bleContinuityCount());

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  int count = bleContinuityCount();

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, "NO APPLE CONTINUITY");
    display.drawStr(3, 44, "DEVICE IN RANGE");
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

    const BleDevice* d = bleContinuityAt(idx);

    if (d == nullptr) {
      break;
    }

    int y = 24 + row * 14;

    if (idx == s_index) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    snprintf(buf, sizeof(buf), "%.12s", bleContinuityText(d->continuity));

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

static void drawDetail() {

  char buf[32];

  const BleDevice* d = nullptr;

  if (s_set) {

    for (int i = 0; i < bleContinuityCount(); i++) {

      const BleDevice* t = bleContinuityAt(i);

      if (t != nullptr && memcmp(t->addr, s_addr, 6) == 0) {
        d = t;
        break;
      }
    }
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "APPLE");

  snprintf(buf, sizeof(buf), "%d/3", s_page + 1);

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (d == nullptr) {

    display.drawStr(3, 30, "DEVICE GONE");
    display.drawStr(3, 44, "BACK = LIST");

    display.sendBuffer();

    return;
  }

  if (s_page == 0) {

    snprintf(buf, sizeof(buf), "NAME %.20s", d->name[0] ? d->name : "-");
    display.drawStr(3, 23, buf);

    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             d->addr[0], d->addr[1], d->addr[2],
             d->addr[3], d->addr[4], d->addr[5]);
    display.drawStr(3, 33, buf);

    snprintf(buf, sizeof(buf), "TYPE %s", bleContinuityText(d->continuity));
    display.drawStr(3, 43, buf);

    snprintf(buf, sizeof(buf), "RSSI %d  %s", d->rssi,
             d->connectable ? "CONN" : "NOCON");
    display.drawStr(3, 53, buf);

    snprintf(buf, sizeof(buf), "SEEN %u  ADV %s", (unsigned)d->seen,
             bleAdvTypeText(d->advType));
    display.drawStr(3, 63, buf);

    display.sendBuffer();

    return;
  }

  int first = (s_page == 1) ? 0 : 32;

  if (d->rawLen == 0) {

    display.drawStr(3, 30, "NO RAW PAYLOAD");
    display.sendBuffer();

    return;
  }

  if (first >= d->rawLen) {

    display.drawStr(3, 30, "NO MORE BYTES");
    display.sendBuffer();

    return;
  }

  snprintf(buf, sizeof(buf), "RAW %u B  %u-%u",
           (unsigned)d->rawLen,
           (unsigned)first,
           (unsigned)((first + 31 < d->rawLen) ? first + 31 : d->rawLen - 1));

  display.drawStr(3, 23, buf);

  for (int line = 0; line < 4; line++) {

    int pos = first + line * 8;

    if (pos >= d->rawLen) {
      break;
    }

    int n = d->rawLen - pos;

    if (n > 8) {
      n = 8;
    }

    int used = 0;

    for (int i = 0; i < n; i++) {

      used += snprintf(buf + used, sizeof(buf) - used, "%02X%s",
                       d->raw[pos + i], (i + 1 < n) ? " " : "");
    }

    display.drawStr(3, 33 + line * 10, buf);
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
  btClassicLeave();

  bleScanEnter();

  s_view = VIEW_LIST;
  s_index = 0;
  s_top = 0;
  s_page = 0;
  s_set = false;
}

static void appLeave() {

  bleScanLeave();
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_LIST) {

    int count = bleContinuityCount();

    if (key == HL_KEY_UP && count > 0) {

      s_index = (s_index + count - 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN && count > 0) {

      s_index = (s_index + 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK && count > 0) {

      const BleDevice* d = bleContinuityAt(s_index);

      if (d != nullptr) {

        memcpy(s_addr, d->addr, 6);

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

    s_page = (s_page + 1) % 3;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_BACK) {

    s_view = VIEW_LIST;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_bleapple;

const hl_app_t hl_app_bleapple = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.apple",
  "Apple Nearby",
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
