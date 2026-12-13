// ==========================================================
// Plugin host, as an application.
//
// "Install / Manage" in the Plugins menu. It raises the board's access point,
// prints the join credentials and the install URL, and serves the upload page
// while it is open. OK re-reads the plugin directory, which matters after a
// package is installed: the menu is rebuilt from the same list.
//
// The access point lives exactly as long as this screen, like the Access Point
// and OTA pages, because the Wi-Fi radio is shared with every scanner.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_PLUGINS

static void appEnter() {

  radioIdle();
  apInfoStop();
  wifiScanLeave();
  cmLeave();
  waLeave();
  probeLeave();
  watchLeave();

  pluginServerEnter();
}

static void appLeave() {

  pluginServerLeave();
}

static void appLoop() {

  pluginServerPoll();
}

static void appDraw() {

  char buf[32];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "PLUGIN HOST");

  snprintf(buf, sizeof(buf), "%d", hlPluginCount());

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  snprintf(buf, sizeof(buf), "SSID %.20s", apSsid());
  display.drawStr(3, 23, buf);

  snprintf(buf, sizeof(buf), "PASS %.20s", apPassword());
  display.drawStr(3, 33, buf);

  // The port is fixed at PLUGIN_PORT; the IP is the usual softAP address.
  snprintf(buf, sizeof(buf), "URL 192.168.4.1:%u", (unsigned)PLUGIN_PORT);
  display.drawStr(3, 43, buf);

  snprintf(buf, sizeof(buf), "PLUGINS %d  %.10s",
           hlPluginCount(), pluginServerStatus());
  display.drawStr(3, 53, buf);

  snprintf(buf, sizeof(buf), "CLIENTS %d  %.8s",
           pluginServerClients(), hlPluginStatus());
  display.drawStr(3, 63, buf);

  display.sendBuffer();
}

static int8_t appKey(uint8_t key) {

  if (key == HL_KEY_OK) {

    // Pick up a package installed from the web page without a reboot. The
    // registry array is rebuilt inside the reload.
    hlPluginsReload();

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_plugins;

const hl_app_t hl_app_plugins = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "core.plugins",
  "Plugins",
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

#endif  // HL_ENABLE_PLUGINS
