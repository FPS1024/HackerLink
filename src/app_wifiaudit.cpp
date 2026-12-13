// ==========================================================
// Security audit, as an application.
//
// The scanner's results, sorted by how much they matter instead of how strong
// they are. Two views: the graded list, and the one network with the reason it
// was graded that way. The audit is a view over wifi_scan, so entering it
// starts or refreshes the same sweep the Network Scanner uses.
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
static int     s_apIndex = -1;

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

  display.drawStr(3, 9, "SEC AUDIT");

  if (wifiScanRunning()) {

    display.drawStr(96, 9, "SCAN..");
  }

  else {

    snprintf(buf, sizeof(buf), "%d", wifiAuditCount());

    display.drawStr(125 - display.getStrWidth(buf), 9, buf);
  }

  display.drawHLine(0, 12, 128);

  int count = wifiAuditCount();

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, wifiScanFailed() ? "SCAN FAILED" : "NO NETWORKS");
    display.drawStr(3, 44, wifiScanFailed() ? "CHECK WIFI" : "LISTENING");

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

    const WifiAuditEntry* e = wifiAuditAt(idx);

    if (e == nullptr) {
      break;
    }

    const ApRecord* ap = apAt(e->apIndex);

    if (ap == nullptr) {
      break;
    }

    int y = 24 + row * 14;

    if (idx == s_index) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    snprintf(buf, sizeof(buf), "%.14s", ap->ssid);

    display.drawStr(6, y, buf);

    const char* risk = wifiAuditRiskText(e->risk);

    display.drawStr(124 - display.getStrWidth(risk), y, risk);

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

static const char* actionText(uint16_t flags) {

  if (flags & AUDIT_OPEN) {
    return "ENABLE WPA2/WPA3";
  }

  if (flags & AUDIT_WEP) {
    return "REPLACE WEP";
  }

  if (flags & AUDIT_TWIN) {
    return "VERIFY BSSID";
  }

  if (flags & AUDIT_WPS) {
    return "DISABLE WPS";
  }

  if (flags & AUDIT_HIDDEN) {
    return "HIDING IS NOT SECURITY";
  }

  return "NO ACTION";
}

static void drawDetail() {

  char buf[40];

  const WifiAuditEntry* e = nullptr;

  for (int i = 0; i < wifiAuditCount(); i++) {

    const WifiAuditEntry* t = wifiAuditAt(i);

    if (t != nullptr && t->apIndex == s_apIndex) {
      e = t;
      break;
    }
  }

  const ApRecord* ap = (e != nullptr) ? apAt(e->apIndex) : nullptr;

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "AUDIT");

  snprintf(buf, sizeof(buf), "%d/2", s_page + 1);

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (e == nullptr || ap == nullptr) {

    display.drawStr(3, 30, "ACCESS POINT GONE");
    display.drawStr(3, 44, "BACK = LIST");

    display.sendBuffer();

    return;
  }

  if (s_page == 0) {

    snprintf(buf, sizeof(buf), "%.24s", ap->ssid);

    display.drawStr(3, 23, buf);

    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             ap->bssid[0], ap->bssid[1], ap->bssid[2],
             ap->bssid[3], ap->bssid[4], ap->bssid[5]);

    display.drawStr(3, 33, buf);

    snprintf(buf, sizeof(buf), "CH %d  RSSI %d", ap->channel, ap->rssi);

    display.drawStr(3, 43, buf);

    snprintf(buf, sizeof(buf), "SEC %s  WPS %s",
             wifiSecText(ap->security), ap->wps ? "YES" : "NO");

    display.drawStr(3, 53, buf);

    char flags[40];

    wifiAuditFlagsText(e->flags, flags, sizeof(flags));

    snprintf(buf, sizeof(buf), "%.24s", flags);

    display.drawStr(3, 63, buf);
  }

  else {

    snprintf(buf, sizeof(buf), "PAIR %s", apCipherText(ap->pairwise));
    display.drawStr(3, 23, buf);

    snprintf(buf, sizeof(buf), "GROUP %s", apCipherText(ap->group));
    display.drawStr(3, 33, buf);

    snprintf(buf, sizeof(buf), "BEACON %s  HIDDEN %s",
             (e->flags & AUDIT_OPEN) ? "OPEN" : "SECURED",
             ap->hidden ? "YES" : "NO");
    display.drawStr(3, 43, buf);

    snprintf(buf, sizeof(buf), "RISK %s", wifiAuditRiskText(e->risk));
    display.drawStr(3, 53, buf);

    snprintf(buf, sizeof(buf), "%.28s", actionText(e->flags));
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
  cmLeave();
  waLeave();
  probeLeave();
  watchLeave();

  wifiAuditEnter();

  s_view = VIEW_LIST;
  s_index = 0;
  s_top = 0;
  s_apIndex = -1;
}

static void appLeave() {

  wifiAuditLeave();
  apInfoStop();
}

static void appLoop() {

  wifiAuditPoll();
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_LIST) {

    int count = wifiAuditCount();

    if (key == HL_KEY_UP && count > 0) {

      s_index = (s_index + count - 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN && count > 0) {

      s_index = (s_index + 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK && count > 0) {

      const WifiAuditEntry* e = wifiAuditAt(s_index);

      if (e != nullptr) {

        s_apIndex = e->apIndex;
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

extern const hl_app_t hl_app_wifiaudit;

const hl_app_t hl_app_wifiaudit = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "wifi.audit",
  "Security Audit",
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
