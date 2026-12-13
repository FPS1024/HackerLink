#include "../include/app.h"

#if HL_ENABLE_PLUGINS

#include <WiFi.h>
#include <WebServer.h>
#include <FFat.h>

// ==========================================================
// Plugin install server.
//
// Same shape as the OTA server: the board raises its own access point, serves
// a small page on PLUGIN_PORT, and writes the uploaded package to FATFS. The
// difference is what happens at the end - the package is verified and renamed
// into /plugins, then the plugin list is reloaded, so no reboot is needed.
//
// The server exists only while the Plugins page is open. Leaving it stops the
// server and drops the access point, as the Wi-Fi radio is shared with every
// other Wi-Fi screen.
// ==========================================================

static WebServer server(PLUGIN_PORT);

static bool serverStarted = false;
static bool routesReady = false;

static char urlBuf[48] = "";
static char statusBuf[48] = "IDLE";

static File uploadFile;
static bool uploadOpen = false;
static unsigned long uploadBytes = 0;

// ----------------------------------------------------------
// Pages
// ----------------------------------------------------------

// A plugin title is data from a package. It is shown on a local admin page, but
// escaping it costs nothing and keeps a title like "<script>" from being markup.
static String htmlEscape(const char* s) {

  String out;

  for (const char* p = s; p != nullptr && *p != 0; p++) {

    switch (*p) {

      case '<':  out += "&lt;";  break;
      case '>':  out += "&gt;";  break;
      case '&':  out += "&amp;"; break;
      case '"':  out += "&quot;"; break;
      default:   out += *p;      break;
    }
  }

  return out;
}

static void handleRoot() {

  String page =
    "<!doctype html><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<style>body{font-family:monospace;background:#111;color:#eee;padding:24px}"
    "input,button{font:inherit;margin-top:12px}code{color:#8fd}"
    "li{margin:6px 0}</style>"
    "<h3>HACKERLINK PLUGINS</h3>"
    "<form method=POST action=/plugins/install enctype=multipart/form-data>"
    "<div><input type=file name=plugin accept=.hlp></div>"
    "<button>Install .hlp</button></form>"
    "<h4>Installed</h4><ul>";

  for (int i = 0; i < hlPluginCount(); i++) {

    const hl_plugin_t* p = hlPluginAt(i);

    if (p == nullptr) {
      continue;
    }

    page += "<li>";
    page += htmlEscape(p->title);
    page += " <code>";
    page += p->id;
    page += "</code> v";
    page += String((unsigned)p->version);
    page += "</li>";
  }

  if (hlPluginCount() == 0) {
    page += "<li>none</li>";
  }

  page += "</ul><p>list: <a href=/plugins/list>/plugins/list</a><br>";
  page += "format: HLPK v1, SHA-256 header<br>";
  page += hlPluginsReady() ? "FATFS: ready" : "FATFS: not ready";
  page += "</p>";

  server.sendHeader("Connection", "close");
  server.send(200, "text/html", page);
}

static void handleList() {

  String out;

  for (int i = 0; i < hlPluginCount(); i++) {

    const hl_plugin_t* p = hlPluginAt(i);

    if (p == nullptr) {
      continue;
    }

    out += p->id;
    out += " ";
    out += p->title;
    out += " v";
    out += String((unsigned)p->version);
    out += " lines=";
    out += String((unsigned)p->lineCount);
    out += "\n";
  }

  server.sendHeader("Connection", "close");
  server.send(200, "text/plain", out);
}

static void handleNotFound() {

  server.sendHeader("Connection", "close");
  server.send(404, "text/plain", "404\n");
}

// ----------------------------------------------------------
// Install
// ----------------------------------------------------------

static void closeUpload(bool remove) {

  if (uploadOpen) {
    uploadFile.close();
    uploadOpen = false;
  }

  if (remove) {
    FFat.remove("/plugins/.upload.tmp");
  }
}

static void handleUpload() {

  HTTPUpload& up = server.upload();

  if (up.status == UPLOAD_FILE_START) {

    closeUpload(true);

    FFat.mkdir("/plugins");

    uploadFile = FFat.open("/plugins/.upload.tmp", FILE_WRITE);

    uploadOpen = (bool)uploadFile;
    uploadBytes = 0;

    snprintf(statusBuf, sizeof(statusBuf), uploadOpen ? "RECEIVING"
                                                      : "OPEN FAIL");
    return;
  }

  if (up.status == UPLOAD_FILE_WRITE) {

    if (!uploadOpen) {
      return;
    }

    size_t n = uploadFile.write(up.buf, up.currentSize);

    uploadBytes += n;

    if (n != up.currentSize) {
      snprintf(statusBuf, sizeof(statusBuf), "WRITE FAIL");
      closeUpload(true);
    }

    return;
  }

  if (up.status == UPLOAD_FILE_END) {

    if (!uploadOpen) {
      return;
    }

    uploadFile.close();
    uploadOpen = false;

    if (uploadBytes == 0) {

      snprintf(statusBuf, sizeof(statusBuf), "EMPTY FILE");
      FFat.remove("/plugins/.upload.tmp");
      return;
    }

    char error[32];

    if (hlPluginInstall("/plugins/.upload.tmp", error, sizeof(error))) {

      snprintf(statusBuf, sizeof(statusBuf), "INSTALLED");
    }

    else {

      snprintf(statusBuf, sizeof(statusBuf), "%s", error);
    }

    return;
  }

  if (up.status == UPLOAD_FILE_ABORTED) {

    closeUpload(true);

    snprintf(statusBuf, sizeof(statusBuf), "ABORTED");
  }
}

static void handleInstallFinished() {

  server.sendHeader("Connection", "close");

  bool ok = strcmp(statusBuf, "INSTALLED") == 0;

  server.send(ok ? 200 : 500, "text/plain", String(statusBuf) + "\n");
}

static void handleRemove() {

  String id = server.arg("id");

  const hl_plugin_t* p = hlPluginFind(id.c_str());

  server.sendHeader("Connection", "close");

  if (p == nullptr) {
    server.send(404, "text/plain", "NO SUCH PLUGIN\n");
    return;
  }

  char path[64];

  snprintf(path, sizeof(path), "/plugins/%s.hlp", p->id);

  FFat.remove(path);

  hlPluginsReload();

  server.send(200, "text/plain", "REMOVED\n");
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

void pluginServerEnter() {

  if (serverStarted) {
    return;
  }

  if (!apRunning()) {
    apModeStart();
  }

  if (!apRunning()) {

    snprintf(statusBuf, sizeof(statusBuf), "AP FAIL");
    snprintf(urlBuf, sizeof(urlBuf), "-");

    return;
  }

  apSetKeepAlive(true);

  snprintf(urlBuf, sizeof(urlBuf), "http://%s:%u/plugins",
           WiFi.softAPIP().toString().c_str(), (unsigned)PLUGIN_PORT);

  if (!routesReady) {

    server.on("/", HTTP_GET, handleRoot);
    server.on("/plugins", HTTP_GET, handleRoot);
    server.on("/plugins/list", HTTP_GET, handleList);
    server.on("/plugins/install", HTTP_POST, handleInstallFinished, handleUpload);
    server.on("/plugins/remove", HTTP_POST, handleRemove);
    server.onNotFound(handleNotFound);

    routesReady = true;
  }

  server.begin();

  serverStarted = true;

  snprintf(statusBuf, sizeof(statusBuf), "READY");

  Serial.print("[plugin] server ");
  Serial.println(urlBuf);
}

void pluginServerLeave() {

  if (serverStarted) {

    server.stop();

    serverStarted = false;
  }

  closeUpload(true);

  apSetKeepAlive(false);
  apModeStop();

  snprintf(statusBuf, sizeof(statusBuf), "IDLE");
}

void pluginServerPoll() {

  if (!serverStarted) {
    return;
  }

  server.handleClient();
}

bool pluginServerRunning() {
  return serverStarted;
}

int pluginServerClients() {
  return serverStarted ? apClients() : 0;
}

const char* pluginServerUrl() {
  return urlBuf;
}

const char* pluginServerStatus() {
  return statusBuf;
}

#endif  // HL_ENABLE_PLUGINS
