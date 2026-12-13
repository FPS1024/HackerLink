#include "../include/app.h"

#if HL_ENABLE_PLUGINS

#include <FFat.h>
#include <SHA2Builder.h>

// ==========================================================
// Declarative plugins.
//
// A plugin package is a signed-by-hash manifest; the firmware only ever
// interprets text. That is the deliberate limit: the ESP32 has no MMU and the
// project has no native loader, so an installed plugin cannot become code.
//
// Storage is FATFS ("/ffat"), which exists in the 16 MB partition table only.
// Packages are uploaded through plugin_server.cpp and land in /plugins.
// ==========================================================

static const char* PLUGIN_DIR = "/plugins";

static hl_plugin_t plugins[HL_PLUGIN_MAX];
static int pluginCount = 0;

static hl_app_t pluginApps[HL_PLUGIN_MAX];
static const hl_caps_t PLUGIN_CAPS = { 0, 0, 0, 0 };

static bool fsReady = false;
static bool initTried = false;

static char statusText[48] = "NOT READY";

// One page at a time; only one plugin app can be mounted.
static uint8_t pluginPage = 0;

// Reused by package parsing. Plugins are small and never read concurrently.
static char payload[HL_PLUGIN_PACKAGE_MAX + 1];

// ----------------------------------------------------------
// Manifest validation
// ----------------------------------------------------------

static void copyText(char* dst, int dstLen, const char* src) {

  if (dstLen <= 0) {
    return;
  }

  int i = 0;

  for (; src[i] != 0 && i < dstLen - 1; i++) {

    char c = src[i];

    if (c == '\r' || c == '\n' || c == '\t') {
      c = ' ';
    }

    dst[i] = c;
  }

  dst[i] = 0;
}

static bool validId(const char* id) {

  int len = (int)strlen(id);

  if (len <= 0 || len >= HL_PLUGIN_ID_LEN) {
    return false;
  }

  if (!(id[0] >= 'a' && id[0] <= 'z')) {
    return false;
  }

  for (int i = 1; i < len; i++) {

    char c = id[i];

    bool ok = (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-';

    if (!ok) {
      return false;
    }
  }

  return true;
}

static bool parseManifest(char* text, int len, hl_plugin_t* out,
                          char* error, int errorLen) {

  memset(out, 0, sizeof(*out));

  // Accept a UTF-8 BOM if the editor wrote one; the manifest itself is ASCII.
  if (len >= 3 &&
      (uint8_t)text[0] == 0xEF &&
      (uint8_t)text[1] == 0xBB &&
      (uint8_t)text[2] == 0xBF) {

    text += 3;
    len -= 3;
  }

  text[len] = 0;

  bool haveId = false;
  bool haveTitle = false;

  char* line = text;

  while (line != nullptr && *line != 0) {

    char* nl = strchr(line, '\n');

    if (nl != nullptr) {
      *nl = 0;
    }

    // Trim CR and surrounding spaces.
    int l = (int)strlen(line);

    while (l > 0 && (line[l - 1] == '\r' || line[l - 1] == ' ' ||
                     line[l - 1] == '\t')) {
      line[--l] = 0;
    }

    char* p = line;

    while (*p == ' ' || *p == '\t') {
      p++;
    }

    char* eq = strchr(p, '=');

    if (eq != nullptr) {

      *eq = 0;

      char* key = p;
      char* val = eq + 1;

      while (*val == ' ' || *val == '\t') {
        val++;
      }

      if (strcmp(key, "id") == 0) {

        copyText(out->id, sizeof(out->id), val);
        haveId = true;
      }

      else if (strcmp(key, "title") == 0) {

        copyText(out->title, sizeof(out->title), val);
        haveTitle = true;
      }

      else if (strcmp(key, "version") == 0) {

        out->version = (uint16_t)strtoul(val, nullptr, 10);
      }

      else if (strcmp(key, "kind") == 0) {

        out->kind = (strcmp(val, "notice") == 0)
                      ? HL_PLUGIN_KIND_NOTICE
                      : HL_PLUGIN_KIND_DETAIL;
      }

      else if (strcmp(key, "line") == 0 && out->lineCount < HL_PLUGIN_LINES) {

        copyText(out->lines[out->lineCount], HL_PLUGIN_LINE_LEN, val);
        out->lineCount++;
      }
    }

    line = (nl != nullptr) ? nl + 1 : nullptr;
  }

  if (!haveId || !haveTitle || !validId(out->id)) {

    snprintf(error, errorLen, "BAD MANIFEST");
    return false;
  }

  if (out->title[0] == 0) {

    snprintf(error, errorLen, "NO TITLE");
    return false;
  }

  return true;
}

// ----------------------------------------------------------
// Package parsing
// ----------------------------------------------------------

static bool parsePackageFile(const char* path, hl_plugin_t* out,
                             char* error, int errorLen, bool deleteOnFail) {

  File f = FFat.open(path, "r");

  if (!f) {
    snprintf(error, errorLen, "OPEN FAIL");
    return false;
  }

  uint8_t header[HL_PLUGIN_HEADER_LEN];

  if (f.read(header, sizeof(header)) != sizeof(header) ||
      memcmp(header, "HLPK", 4) != 0) {

    snprintf(error, errorLen, "BAD HEADER");
    f.close();

    if (deleteOnFail) {
      FFat.remove(path);
    }

    return false;
  }

  uint16_t format = 0;
  uint16_t headerLen = 0;
  uint32_t payloadLen = 0;

  memcpy(&format, header + 4, 2);
  memcpy(&headerLen, header + 6, 2);
  memcpy(&payloadLen, header + 8, 4);

  if (format != 1 || headerLen != HL_PLUGIN_HEADER_LEN) {
    snprintf(error, errorLen, "BAD FORMAT");
  }

  else if (payloadLen == 0 || payloadLen > (uint32_t)HL_PLUGIN_PACKAGE_MAX) {
    snprintf(error, errorLen, "BAD SIZE");
  }

  else if (f.read((uint8_t*)payload, payloadLen) != payloadLen) {
    snprintf(error, errorLen, "SHORT FILE");
  }

  else {

    payload[payloadLen] = 0;

    SHA256Builder sha;

    sha.begin();
    sha.add((const uint8_t*)payload, payloadLen);
    sha.calculate();

    uint8_t digest[32];

    sha.getBytes(digest);

    if (memcmp(digest, header + 12, 32) != 0) {
      snprintf(error, errorLen, "HASH MISMATCH");
    }

    else {

      bool ok = parseManifest(payload, (int)payloadLen, out, error, errorLen);

      f.close();

      if (!ok && deleteOnFail) {
        FFat.remove(path);
      }

      return ok;
    }
  }

  f.close();

  if (deleteOnFail) {
    FFat.remove(path);
  }

  return false;
}

// ----------------------------------------------------------
// Generic plugin app
// ----------------------------------------------------------

static const hl_plugin_t* currentPlugin() {

  const hl_app_t* app = hlAppCurrent();

  if (app == nullptr || app->id == nullptr) {
    return nullptr;
  }

  return hlPluginFind(app->id);
}

static int pluginPages(const hl_plugin_t* p) {

  if (p == nullptr) {
    return 1;
  }

  int pages = (p->lineCount + 3) / 4;

  return (pages < 1) ? 1 : pages;
}

static void pluginEnter() {

  pluginPage = 0;
}

static void pluginLeave() {
}

static int8_t pluginKey(uint8_t key) {

  const hl_plugin_t* p = currentPlugin();

  if (p == nullptr) {
    return HL_KEY_IGNORED;
  }

  int pages = pluginPages(p);

  if (key == HL_KEY_UP) {

    pluginPage = (pluginPage + pages - 1) % pages;

    return HL_KEY_HANDLED;
  }

  if (key == HL_KEY_DOWN || key == HL_KEY_OK) {

    pluginPage = (pluginPage + 1) % pages;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static void pluginDraw() {

  const hl_plugin_t* p = currentPlugin();

  hl_line_t lines[4] = {};
  hl_scene_t scene = {};

  int n = 0;

  if (p == nullptr) {

    lines[0].text = "PLUGIN NOT LOADED";
    lines[0].role = HL_TXT_PLAIN;
    n = 1;
  }

  else {

    int pages = pluginPages(p);

    if (pluginPage >= pages) {
      pluginPage = pages - 1;
    }

    int start = pluginPage * 4;

    for (int i = 0; i < 4 && start + i < p->lineCount; i++) {

      lines[n].text = p->lines[start + i];
      lines[n].role = HL_TXT_PLAIN;
      n++;
    }

    if (n == 0) {
      lines[0].text = "EMPTY PLUGIN";
      lines[0].role = HL_TXT_PLAIN;
      n = 1;
    }
  }

  scene.head.kind = HL_SC_DETAIL;
  scene.head.title = (p != nullptr) ? p->title : "PLUGIN";
  scene.head.badge = (p != nullptr && p->kind == HL_PLUGIN_KIND_NOTICE)
                       ? "NOTICE" : "PLUGIN";
  scene.head.hint = (p != nullptr && pluginPages(p) > 1)
                      ? "UP/DN PAGE  BACK" : "BACK";

  scene.u.detail.lines = lines;
  scene.u.detail.count = (uint16_t)n;
  scene.u.detail.first = 0;
  scene.u.detail.page = pluginPage;
  scene.u.detail.pages = (uint16_t)pluginPages(p);

  hlUiDraw(&scene);
}

static void buildApps() {

  for (int i = 0; i < pluginCount; i++) {

    hl_app_t& a = pluginApps[i];

    memset(&a, 0, sizeof(a));

    a.abi = HL_ABI_VERSION;
    a.struct_size = sizeof(hl_app_t);
    a.id = plugins[i].id;
    a.title = plugins[i].title;
    a.caps = &PLUGIN_CAPS;
    a.enter = pluginEnter;
    a.leave = pluginLeave;
    a.loop = nullptr;
    a.key = pluginKey;
    a.draw = pluginDraw;
    a.radio = HL_RADIO_NONE;
    a.flags = 0;
  }
}

// ----------------------------------------------------------
// Public interface
// ----------------------------------------------------------

bool hlPluginsInit() {

  if (initTried) {
    return fsReady;
  }

  initTried = true;

  // Format on first boot. On a 16 MB board this is the 9.9 MB FATFS
  // partition; there is nothing to lose if it is blank.
  fsReady = FFat.begin(true);

  if (!fsReady) {

    snprintf(statusText, sizeof(statusText), "FS FAIL");

    Serial.println("[plugin] FATFS mount failed");

    buildApps();

    return false;
  }

  FFat.mkdir(PLUGIN_DIR);

  Serial.printf("[plugin] FATFS ready, %u/%u bytes used\n",
                (unsigned)FFat.usedBytes(), (unsigned)FFat.totalBytes());

  return hlPluginsReload();
}

bool hlPluginsReload() {

  pluginCount = 0;

  if (!fsReady) {

    buildApps();

    snprintf(statusText, sizeof(statusText), "FS NOT READY");

    return false;
  }

  FFat.mkdir(PLUGIN_DIR);

  File dir = FFat.open(PLUGIN_DIR);

  if (!dir || !dir.isDirectory()) {

    buildApps();

    snprintf(statusText, sizeof(statusText), "NO DIR");

    return false;
  }

  File entry = dir.openNextFile();

  while (entry && pluginCount < HL_PLUGIN_MAX) {

    if (!entry.isDirectory()) {

      String path = entry.path();

      if (path.endsWith(".hlp")) {

        hl_plugin_t parsed;
        char error[32];

        if (parsePackageFile(path.c_str(), &parsed, error, sizeof(error), false)) {

          bool duplicate = false;

          for (int i = 0; i < pluginCount; i++) {

            if (strcmp(plugins[i].id, parsed.id) == 0) {
              duplicate = true;
              break;
            }
          }

          if (!duplicate) {

            plugins[pluginCount++] = parsed;

            Serial.printf("[plugin] %s  %s  v%u  %u lines\n",
                          parsed.id, parsed.title, (unsigned)parsed.version,
                          (unsigned)parsed.lineCount);
          }
        }

        else {

          Serial.printf("[plugin] skip %s: %s\n", path.c_str(), error);
        }
      }
    }

    entry.close();

    entry = dir.openNextFile();
  }

  // If the table filled up, the loop stopped with one more entry already open.
  if (entry) {
    entry.close();
  }

  dir.close();

  // Stable menu order, independent of directory iteration.
  for (int i = 1; i < pluginCount; i++) {

    hl_plugin_t item = plugins[i];

    int j = i - 1;

    while (j >= 0 && strcmp(plugins[j].id, item.id) > 0) {

      plugins[j + 1] = plugins[j];

      j--;
    }

    plugins[j + 1] = item;
  }

  buildApps();

  snprintf(statusText, sizeof(statusText), "READY %d", pluginCount);

  // The registry array includes one descriptor per plugin. Rebuilding it here
  // means an install is visible without a reboot.
  hlAppRegistryRebuild();

  return true;
}

bool hlPluginsReady() {
  return fsReady;
}

int hlPluginCount() {
  return pluginCount;
}

const hl_plugin_t* hlPluginAt(int index) {

  if (index < 0 || index >= pluginCount) {
    return nullptr;
  }

  return &plugins[index];
}

const hl_plugin_t* hlPluginFind(const char* id) {

  if (id == nullptr) {
    return nullptr;
  }

  for (int i = 0; i < pluginCount; i++) {

    if (strcmp(plugins[i].id, id) == 0) {
      return &plugins[i];
    }
  }

  return nullptr;
}

bool hlPluginInstall(const char* path, char* error, int errorLen) {

  if (!fsReady) {
    snprintf(error, errorLen, "FS NOT READY");
    return false;
  }

  hl_plugin_t parsed;

  if (!parsePackageFile(path, &parsed, error, errorLen, true)) {
    return false;
  }

  char finalPath[64];

  snprintf(finalPath, sizeof(finalPath), "%s/%s.hlp", PLUGIN_DIR, parsed.id);

  if (FFat.exists(finalPath)) {
    FFat.remove(finalPath);
  }

  if (!FFat.rename(path, finalPath)) {

    snprintf(error, errorLen, "RENAME FAIL");
    FFat.remove(path);
    return false;
  }

  hlPluginsReload();

  return true;
}

int hlPluginAppCount() {
  return pluginCount;
}

const hl_app_t* hlPluginAppAt(int index) {

  if (index < 0 || index >= pluginCount) {
    return nullptr;
  }

  return &pluginApps[index];
}

const char* hlPluginStatus() {
  return statusText;
}

#endif  // HL_ENABLE_PLUGINS
