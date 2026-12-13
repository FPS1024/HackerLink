// ==========================================================
// Intrusion watch, as an application.
//
// The list is the transmitters that sent deauth or disassoc frames, busiest
// first. The header carries the rolling rate and a three-state verdict, so a
// glance is enough: CLEAR is background noise, WATCH is unusual, ALERT is a
// flood. The detail page names the reason code, which is what separates an
// access point evicting a client from a forged frame.
// ==========================================================

#include "../include/app.h"

enum {
  VIEW_LIST = 0,
  VIEW_DETAIL = 1
};

static uint8_t s_view = VIEW_LIST;
static int     s_index = 0;
static int     s_top = 0;
static uint8_t s_addr[6] = {0, 0, 0, 0, 0, 0};
static bool    s_set = false;

// ----------------------------------------------------------
// Drawing
// ----------------------------------------------------------

static const char* statusText(uint8_t st) {

  switch (st) {

    case 2:  return "ALERT";
    case 1:  return "WATCH";
    default: return "CLEAR";
  }
}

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

  display.drawStr(3, 9, "INTRUSION");

  const char* st = statusText(watchStatus());

  display.drawStr(125 - display.getStrWidth(st), 9, st);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  // Counters are since the screen opened and can grow without bound during a
  // flood; four digits is enough to tell "a few" from "a lot" and keeps the
  // line inside 128 px.
  unsigned long d = watchDeauthTotal();
  unsigned long a = watchDisassocTotal();

  if (d > 9999) {
    d = 9999;
  }

  if (a > 9999) {
    a = 9999;
  }

  snprintf(buf, sizeof(buf), "CH%d D%lu A%lu %u/10s",
           watchChannel(), d, a, (unsigned)watchWindowFrames());

  display.drawStr(3, 22, buf);

  int count = watchCount();

  if (count == 0) {

    display.drawStr(3, 38, "NO DEAUTH FRAMES");
    display.drawStr(3, 52, "WATCHING CH 1-13");
    display.drawStr(3, 63, "BACK = LEAVE");

    display.sendBuffer();

    return;
  }

  keepCursorVisible(count);

  for (int row = 0; row < 3; row++) {

    int idx = s_top + row;

    if (idx >= count) {
      break;
    }

    const WatchSource* s = watchAt(idx);

    if (s == nullptr) {
      break;
    }

    int y = 34 + row * 12;

    if (idx == s_index) {

      display.drawBox(1, y - 8, 126, 11);

      display.setDrawColor(0);
    }

    const char* vendor = s->broadcast ? "BCAST" : ouiVendor(s->addr);

    snprintf(buf, sizeof(buf), "%.6s %02X:%02X", vendor,
             s->addr[4], s->addr[5]);

    display.drawStr(6, y, buf);

    snprintf(buf, sizeof(buf), "%u", (unsigned)s->count);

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

  const WatchSource* s = nullptr;

  if (s_set) {

    for (int i = 0; i < watchCount(); i++) {

      const WatchSource* t = watchAt(i);

      if (t != nullptr && memcmp(t->addr, s_addr, 6) == 0) {
        s = t;
        break;
      }
    }
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "SOURCE");

  display.drawStr(125 - display.getStrWidth("OK=CLR"), 9, "OK=CLR");

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (s == nullptr) {

    display.drawStr(3, 30, "SOURCE GONE");
    display.drawStr(3, 44, "BACK = LIST");

    display.sendBuffer();

    return;
  }

  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           s->addr[0], s->addr[1], s->addr[2],
           s->addr[3], s->addr[4], s->addr[5]);

  display.drawStr(3, 23, buf);

  snprintf(buf, sizeof(buf), "%.10s  FRAMES %u",
           ouiVendor(s->addr), (unsigned)s->count);

  display.drawStr(3, 33, buf);

  snprintf(buf, sizeof(buf), "CH %d  REASON %u",
           s->channel, (unsigned)s->lastReason);

  display.drawStr(3, 43, buf);

  snprintf(buf, sizeof(buf), "%.24s", watchReasonText(s->lastReason));

  display.drawStr(3, 53, buf);

  if (s->broadcast) {

    display.drawStr(3, 63, "BROADCAST TO ALL");
  }

  else {

    snprintf(buf, sizeof(buf), "VICTIM %02X:%02X:%02X",
             s->victim[3], s->victim[4], s->victim[5]);

    display.drawStr(3, 63, buf);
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
  probeLeave();

  watchEnter();

  s_view = VIEW_LIST;
  s_index = 0;
  s_top = 0;
  s_set = false;
}

static void appLeave() {

  watchLeave();
}

static void appLoop() {

  watchPoll();
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_LIST) {

    int count = watchCount();

    if (key == HL_KEY_UP && count > 0) {

      s_index = (s_index + count - 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN && count > 0) {

      s_index = (s_index + 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK && count > 0) {

      const WatchSource* s = watchAt(s_index);

      if (s != nullptr) {

        memcpy(s_addr, s->addr, 6);

        s_set = true;
        s_view = VIEW_DETAIL;
      }

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  // DETAIL: OK drops the counters, which is also the only way to make a stale
  // flood on the screen go away without leaving the screen.
  if (key == HL_KEY_OK) {

    watchReset();

    s_set = false;
    s_view = VIEW_LIST;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_BACK) {

    s_view = VIEW_LIST;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_wifiwatch;

const hl_app_t hl_app_wifiwatch = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "wifi.watch",
  "Intrusion Watch",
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
