// ==========================================================
// Application registry and loader.
//
// Two apps are migrated onto the ABI at this point: System Info and the
// sub-GHz Signal Monitor. They were chosen because both are self contained
// (one draws four pages, the other only listens) and because they prove the two
// interesting cases: an app that needs no radio at all, and one that needs the
// CC1101 and nothing else.
//
// Everything else still lives in the old page dispatch. That is deliberate: the
// registry has to be proven on real code before twenty screens are dragged
// across, and a half migrated tree that still boots is worth more than a big
// bang that does not.
// ==========================================================

#include "../include/app.h"

#if HL_APP_DIAG
#include <esp_heap_caps.h>
#endif

// Registered applications. Adding one is a single line here plus its own
// translation unit; nothing else in the tree has to change.
extern const hl_app_t hl_app_sysinfo;
extern const hl_app_t hl_app_monitor;
extern const hl_app_t hl_app_wifiscan;
extern const hl_app_t hl_app_wifiaudit;
extern const hl_app_t hl_app_wifiprobe;
extern const hl_app_t hl_app_wifiwatch;
extern const hl_app_t hl_app_wifiap;
extern const hl_app_t hl_app_chanmon;
extern const hl_app_t hl_app_wifianalyzer;

#if HL_ENABLE_PLUGINS
extern const hl_app_t hl_app_plugins;
#endif

#if HL_ENABLE_BT
extern const hl_app_t hl_app_blescan;
extern const hl_app_t hl_app_bleexplorer;
extern const hl_app_t hl_app_beacon;
extern const hl_app_t hl_app_bleapple;
extern const hl_app_t hl_app_applesim;
extern const hl_app_t hl_app_signal;
extern const hl_app_t hl_app_classic;
extern const hl_app_t hl_app_blegatt;
#endif

// Built-in order is the menu order and must stay stable. Installed plugins are
// appended after these at runtime, which is why the table is no longer const:
// the array itself lives in RAM, the descriptors still live in flash.
static const hl_app_t* const BUILTIN_APPS[] = {
  &hl_app_sysinfo,
  &hl_app_monitor,

  &hl_app_wifiscan,
  &hl_app_wifiaudit,
  &hl_app_wifiprobe,
  &hl_app_wifiwatch,
  &hl_app_wifiap,
  &hl_app_chanmon,
  &hl_app_wifianalyzer,

#if HL_ENABLE_PLUGINS
  &hl_app_plugins,
#endif

#if HL_ENABLE_BT
  &hl_app_blescan,
  &hl_app_bleexplorer,
  &hl_app_beacon,
  &hl_app_bleapple,
  &hl_app_applesim,
  &hl_app_signal,
  &hl_app_classic,
  &hl_app_blegatt,
#endif
};

static const int BUILTIN_COUNT =
  (int)(sizeof(BUILTIN_APPS) / sizeof(BUILTIN_APPS[0]));

// Headroom for the plugin loader. 48 leaves room for every built-in plus a
// full plugin directory many times over; the array is pointers, so the cost is
// a few hundred bytes of RAM.
static const int HL_APP_MAX = 48;

static const hl_app_t* s_apps[HL_APP_MAX];
static int s_appCount = 0;

static const hl_app_t* s_active = nullptr;

static void addApp(const hl_app_t* app) {

  if (app == nullptr || s_appCount >= HL_APP_MAX) {
    return;
  }

  s_apps[s_appCount++] = app;
}

void hlAppRegistryRebuild(void) {

  s_appCount = 0;

  for (int i = 0; i < BUILTIN_COUNT; i++) {
    addApp(BUILTIN_APPS[i]);
  }

#if HL_ENABLE_PLUGINS
  for (int i = 0; i < hlPluginAppCount(); i++) {
    addApp(hlPluginAppAt(i));
  }
#endif
}

// ----------------------------------------------------------
// ABI validation
// ----------------------------------------------------------

// An app is only accepted when the loader can trust every field it is about to
// call. This is checked once per mount, not once per frame: a descriptor is
// const and lives in flash, it cannot change underneath us.
static bool abiAccept(const hl_app_t* app) {

  if (app == nullptr) {
    return false;
  }

  if ((app->abi >> 16) != HL_ABI_MAJOR) {
    return false;
  }

  if (app->struct_size < HL_APP_MIN_SIZE) {
    return false;
  }

  if (app->id == nullptr || app->title == nullptr) {
    return false;
  }

  if (app->enter == nullptr || app->leave == nullptr || app->draw == nullptr) {
    return false;
  }

  // The id is persisted, so an over long one would be truncated differently by
  // every writer. Refuse it here instead of silently corrupting a key later.
  size_t n = strlen(app->id);

  if (n == 0 || n > HL_APP_ID_MAX) {
    return false;
  }

  return true;
}

// ----------------------------------------------------------
// Radio arbitration
// ----------------------------------------------------------

// Called before enter(). Every front end the app did not ask for is stopped,
// which mirrors what gotoPage() does for legacy pages, and keeps the rule in one
// place for anything mounted through the registry. Each stop call is written to
// return immediately when its module is idle, so no bookkeeping is needed.
static void releaseRadios(uint8_t keep) {

  if ((keep & HL_RADIO_WIFI) == 0) {
    wifiScanLeave();
    apInfoStop();
    cmLeave();
    waLeave();
    probeLeave();
    watchLeave();
    otaLeave();   // stops the upload server before the interface goes away
    apModeStop();
  }

#if HL_ENABLE_BT
  if ((keep & HL_RADIO_BT) == 0) {
    bleScanLeave();     // the device table survives, only the scan stops
    btClassicLeave();
  }
#endif

  if ((keep & HL_RADIO_SUBGHZ) == 0) {
    radioIdle();
  }
}

const char* hlRadioText(uint8_t mask) {

  if (mask == HL_RADIO_NONE) {
    return "none";
  }

  if (mask & HL_RADIO_SUBGHZ) {
    return "sub-ghz";
  }

  if (mask & HL_RADIO_WIFI) {
    return "wifi";
  }

  if (mask & HL_RADIO_BT) {
    return "bt";
  }

  return "?";
}

// ----------------------------------------------------------
// Enumeration and lookup
// ----------------------------------------------------------

int hlAppCount(void) {

  if (s_appCount == 0) {
    hlAppRegistryRebuild();
  }

  return s_appCount;
}

const hl_app_t* hlAppAt(int index) {

  if (s_appCount == 0) {
    hlAppRegistryRebuild();
  }

  if (index < 0 || index >= s_appCount) {
    return nullptr;
  }

  return s_apps[index];
}

const hl_app_t* hlAppFind(const char* id) {

  if (id == nullptr) {
    return nullptr;
  }

  if (s_appCount == 0) {
    hlAppRegistryRebuild();
  }

  for (int i = 0; i < s_appCount; i++) {

    if (s_apps[i]->id != nullptr && strcmp(s_apps[i]->id, id) == 0) {

      return abiAccept(s_apps[i]) ? s_apps[i] : nullptr;
    }
  }

  return nullptr;
}

// ----------------------------------------------------------
// Mount / unmount
// ----------------------------------------------------------

bool hlAppMount(const hl_app_t* app) {

  if (!abiAccept(app)) {

    Serial.printf("[app] refused %s (abi %u.%u, size %u)\n",
                  app != nullptr && app->id != nullptr ? app->id : "?",
                  app != nullptr ? (unsigned)(app->abi >> 16) : 0u,
                  app != nullptr ? (unsigned)(app->abi & 0xFFFF) : 0u,
                  app != nullptr ? (unsigned)app->struct_size : 0u);

    return false;
  }

  if (s_active != nullptr) {
    hlAppUnmount();
  }

  releaseRadios(app->radio);

  s_active = app;

  app->enter();

  return true;
}

void hlAppUnmount(void) {

  if (s_active == nullptr) {
    return;
  }

  s_active->leave();

  s_active = nullptr;
}

bool hlAppIs(const char* id) {

  if (s_active == nullptr || id == nullptr) {
    return false;
  }

  return s_active->id != nullptr && strcmp(s_active->id, id) == 0;
}

bool hlAppActive(void) {

  return s_active != nullptr;
}

const hl_app_t* hlAppCurrent(void) {

  return s_active;
}

// ----------------------------------------------------------
// Forwarding
// ----------------------------------------------------------

// Only measures. The task watchdog is not armed for apps: a reset in the middle
// of a capture is worse than a slow frame, and the report below is enough to
// find the offender during development.
void hlAppLoop(void) {

  if (s_active == nullptr || s_active->loop == nullptr) {
    return;
  }

  uint32_t t0 = micros();

  s_active->loop();

  uint32_t dt = micros() - t0;

  const hl_caps_t* caps = s_active->caps;

  uint32_t budget = (caps != nullptr && caps->loop_budget_ms != 0)
                      ? (uint32_t)caps->loop_budget_ms * 1000u
                      : 50000u;

#if HL_APP_DIAG
  static uint32_t lastReport = 0;

  if (dt > budget && millis() - lastReport > 2000) {

    lastReport = millis();

    Serial.printf("[app] %s loop %u us > %u us budget\n",
                  s_active->id, (unsigned)dt, (unsigned)budget);
  }
#else
  (void)dt;
  (void)budget;
#endif
}

void hlAppDraw(void) {

  if (s_active == nullptr) {
    return;
  }

  s_active->draw();
}

bool hlAppDispatchKey(uint8_t key) {

  if (s_active == nullptr) {
    return false;
  }

  if (s_active->key == nullptr) {
    return false;
  }

  // Clamped: the ABI only defines four keys today, and an app that indexes a
  // table with this value must never see five.
  if (key > (uint8_t)HL_KEY_OK) {
    return false;
  }

  return s_active->key(key) == HL_KEY_HANDLED;
}

// ----------------------------------------------------------
// Diagnostics
// ----------------------------------------------------------

void hlAppSelfTest(void) {

  Serial.printf("[app] abi %u.%u  min size %u  struct %u\n",
                (unsigned)HL_ABI_MAJOR,
                (unsigned)HL_ABI_MINOR,
                (unsigned)HL_APP_MIN_SIZE,
                (unsigned)sizeof(hl_app_t));

  for (int i = 0; i < s_appCount; i++) {

    const hl_app_t* a = s_apps[i];

    bool ok = abiAccept(a);

    Serial.printf("[app] %s %-16s radio=%-7s caps=%u/%u/%ums\n",
                  ok ? "ok  " : "FAIL",
                  a->id != nullptr ? a->id : "?",
                  hlRadioText(a->radio),
                  a->caps != nullptr ? (unsigned)a->caps->stack_bytes : 0u,
                  a->caps != nullptr ? (unsigned)a->caps->heap_bytes : 0u,
                  a->caps != nullptr ? (unsigned)a->caps->loop_budget_ms : 0u);
  }

#if HL_APP_DIAG
  Serial.printf("[app] heap %u free, largest block %u\n",
                (unsigned)ESP.getFreeHeap(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
#endif
}