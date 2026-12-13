// ==========================================================
// Apple pairing simulation, as an application.
//
// A controlled test tool for Apple proximity advertisements. The flow is
// deliberately explicit: category -> item -> confirm -> broadcast for a fixed
// window, then stop. There is no model rotation, no background advertising and
// no automatic restart.
//
// Two payload families are implemented:
//
//   AirPods (Proximity Pairing, type 0x07), 31 bytes:
//     1e ff 4c 00 07 19 07 <model lo> <model hi> 75 aa 30 01 00 00 45
//     <left> <right> <case> <12-byte tail>
//
//   Apple TV / HomePod / Vision Pro (Nearby Action, type 0x0f), 23 bytes:
//     16 ff 4c 00 04 04 2a 00 00 00 0f 05 c1 <action> 60 4c 95
//     00 00 10 00 00 00
//
// The action byte selects the card iOS renders: 0x01 Apple TV setup, 0x0b
// HomePod setup, 0x2f/0x30 Vision Pro. The values and the 23-byte prefix come
// from the AppleJuice reference, which matches its Python payloads.
//
// The user chooses the exact item; the board never cycles through them.
// ==========================================================

#include "../include/app.h"

#if HL_ENABLE_BT

#include <esp_system.h>

enum {
  VIEW_CATEGORIES = 0,
  VIEW_ITEMS = 1,
  VIEW_CONFIRM = 2,
  VIEW_RUN = 3,
  VIEW_ERROR = 4,
  VIEW_NOTICE = 5
};

static const unsigned long BROADCAST_MS = 15000;

// ----------------------------------------------------------
// AirPods payload
// ----------------------------------------------------------

struct AirPodsModel {
  const char* name;
  uint8_t lo;
  uint8_t hi;
};

static const AirPodsModel AIRPODS_MODELS[] = {
  { "AIRPODS 1",     0x02, 0x20 },
  { "AIRPODS 2",     0x0F, 0x20 },
  { "AIRPODS 3",     0x13, 0x20 },
  { "AIRPODS PRO",   0x0E, 0x20 },
  { "AIRPODS PRO 2", 0x14, 0x20 },
  { "AIRPODS MAX",   0x0A, 0x20 },
};

// Beats use the same 0x07 Proximity Pairing frame; only the model ID changes.
static const AirPodsModel BEATS_MODELS[] = {
  { "POWERBEATS3",    0x03, 0x20 },
  { "BEATSX",         0x05, 0x20 },
  { "SOLO3",          0x06, 0x20 },
  { "PILL+",          0x09, 0x20 },
  { "POWERBEATS PRO", 0x0B, 0x20 },
  { "SOLO PRO",       0x0C, 0x20 },
  { "STUDIO BUDS",    0x11, 0x20 },
  { "FIT PRO",        0x12, 0x20 },
  { "BUDS +",         0x16, 0x20 },
  { "STUDIO PRO",     0x17, 0x20 },
};

static const uint8_t AIRPODS_TEMPLATE[31] = {
  0x1e, 0xff, 0x4c, 0x00, 0x07, 0x19, 0x07, 0x02, 0x20, 0x75, 0xaa, 0x30,
  0x01, 0x00, 0x00, 0x45,
  0x12, 0x12, 0x12,
  0xda, 0x29, 0x58, 0xab, 0x8d, 0x29, 0x40, 0x3d, 0x5c, 0x1b, 0x93, 0x3a
};

// ----------------------------------------------------------
// Apple TV payload
// ----------------------------------------------------------

struct TvAction {
  const char* name;
  uint8_t action;
};

static const TvAction TV_ACTIONS[] = {
  { "TV SETUP",      0x01 },   // set up a new Apple TV
  { "TV PAIR",       0x06 },   // pairing confirmation / keyboard
  { "NEW USER",      0x20 },   // add a new user
  { "APPLE ID",      0x2B },   // share Apple ID
  { "KEYBOARD",      0x13 },   // keyboard request
  { "NETWORK",       0x27 },   // connect to network
  { "AUDIO SYNC",    0xC0 },   // wireless audio sync
  { "HOMEKIT",       0x0D },   // HomeKit setup
  { "COLOR BALANCE", 0x1E },   // TV colour balance
};

// Shared Nearby Action frame. Byte 13 is the action; the rest is the Apple
// header/auth-tag/filler from the reference payloads.
static const uint8_t NEARBY_TEMPLATE[23] = {
  0x16, 0xff, 0x4c, 0x00, 0x04, 0x04, 0x2a, 0x00, 0x00, 0x00,
  0x0f, 0x05, 0xc1, 0x01, 0x60, 0x4c, 0x95, 0x00, 0x00, 0x10,
  0x00, 0x00, 0x00
};

static const TvAction HOMEPOD_ACTIONS[] = {
  { "HOMEPOD SETUP", 0x0B },
};

static const TvAction VISION_ACTIONS[] = {
  { "VISION PRO 2F", 0x2F },
  { "VISION PRO 30", 0x30 },
};

// Nearby Action values that are about the iPhone/iPad itself rather than a
// specific Apple TV or speaker. Kept separate so the Apple TV list stays clean.
static const TvAction SYSTEM_ACTIONS[] = {
  { "APPLE WATCH",   0x05 },
  { "QUICK START 09", 0x09 },
  { "QUICK START 0C", 0x0C },
  { "HOMEKIT",       0x0D },
  { "TRANSFER NUM",  0x27 },
  { "WIFI SHARE",    0x08 },
};

// ----------------------------------------------------------
// Categories
// ----------------------------------------------------------

enum {
  CAT_AIRPODS = 0,
  CAT_BEATS = 1,
  CAT_APPLETV = 2,
  CAT_HOMEPOD = 3,
  CAT_VISION = 4,
  CAT_SYSTEM = 5,
  CAT_COUNT
};

static const char* CATEGORY_NAMES[CAT_COUNT] = {
  "AIRPODS",
  "BEATS",
  "APPLE TV",
  "HOMEPOD",
  "VISION PRO",
  "SYSTEM"
};

static int categoryCount(int cat) {

  switch (cat) {

    case CAT_AIRPODS:
      return (int)(sizeof(AIRPODS_MODELS) / sizeof(AIRPODS_MODELS[0]));

    case CAT_BEATS:
      return (int)(sizeof(BEATS_MODELS) / sizeof(BEATS_MODELS[0]));

    case CAT_APPLETV:
      return (int)(sizeof(TV_ACTIONS) / sizeof(TV_ACTIONS[0]));

    case CAT_HOMEPOD:
      return (int)(sizeof(HOMEPOD_ACTIONS) / sizeof(HOMEPOD_ACTIONS[0]));

    case CAT_VISION:
      return (int)(sizeof(VISION_ACTIONS) / sizeof(VISION_ACTIONS[0]));

    case CAT_SYSTEM:
      return (int)(sizeof(SYSTEM_ACTIONS) / sizeof(SYSTEM_ACTIONS[0]));

    default:
      return 0;
  }
}

static const char* itemName(int cat, int index) {

  if (cat == CAT_AIRPODS &&
      index >= 0 && index < (int)(sizeof(AIRPODS_MODELS) / sizeof(AIRPODS_MODELS[0]))) {

    return AIRPODS_MODELS[index].name;
  }

  if (cat == CAT_BEATS &&
      index >= 0 && index < (int)(sizeof(BEATS_MODELS) / sizeof(BEATS_MODELS[0]))) {

    return BEATS_MODELS[index].name;
  }

  if (cat == CAT_APPLETV &&
      index >= 0 && index < (int)(sizeof(TV_ACTIONS) / sizeof(TV_ACTIONS[0]))) {

    return TV_ACTIONS[index].name;
  }

  if (cat == CAT_HOMEPOD &&
      index >= 0 && index < (int)(sizeof(HOMEPOD_ACTIONS) / sizeof(HOMEPOD_ACTIONS[0]))) {

    return HOMEPOD_ACTIONS[index].name;
  }

  if (cat == CAT_VISION &&
      index >= 0 && index < (int)(sizeof(VISION_ACTIONS) / sizeof(VISION_ACTIONS[0]))) {

    return VISION_ACTIONS[index].name;
  }

  if (cat == CAT_SYSTEM &&
      index >= 0 && index < (int)(sizeof(SYSTEM_ACTIONS) / sizeof(SYSTEM_ACTIONS[0]))) {

    return SYSTEM_ACTIONS[index].name;
  }

  return "-";
}

static uint8_t nearbyAction(int cat, int index) {

  if (cat == CAT_APPLETV &&
      index >= 0 && index < (int)(sizeof(TV_ACTIONS) / sizeof(TV_ACTIONS[0]))) {

    return TV_ACTIONS[index].action;
  }

  if (cat == CAT_HOMEPOD &&
      index >= 0 && index < (int)(sizeof(HOMEPOD_ACTIONS) / sizeof(HOMEPOD_ACTIONS[0]))) {

    return HOMEPOD_ACTIONS[index].action;
  }

  if (cat == CAT_VISION &&
      index >= 0 && index < (int)(sizeof(VISION_ACTIONS) / sizeof(VISION_ACTIONS[0]))) {

    return VISION_ACTIONS[index].action;
  }

  if (cat == CAT_SYSTEM &&
      index >= 0 && index < (int)(sizeof(SYSTEM_ACTIONS) / sizeof(SYSTEM_ACTIONS[0]))) {

    return SYSTEM_ACTIONS[index].action;
  }

  return 0;
}

// ----------------------------------------------------------
// State
// ----------------------------------------------------------

static uint8_t s_view = VIEW_CATEGORIES;

static int s_category = 0;
static int s_item = 0;

static int s_index = 0;
static int s_top = 0;

static bool s_running = false;
static unsigned long s_startAt = 0;

static uint8_t s_payload[31];
static uint8_t s_payloadLen = 0;

// ----------------------------------------------------------
// Payload construction
// ----------------------------------------------------------

static void buildPayload(int cat, int item) {

  if (cat == CAT_AIRPODS || cat == CAT_BEATS) {

    memcpy(s_payload, AIRPODS_TEMPLATE, sizeof(AIRPODS_TEMPLATE));

    const AirPodsModel& model = (cat == CAT_AIRPODS)
                                  ? AIRPODS_MODELS[item]
                                  : BEATS_MODELS[item];

    s_payload[7] = model.lo;
    s_payload[8] = model.hi;

    uint32_t r = esp_random();

    s_payload[16] = (uint8_t)(1 + (r % 100));            // left
    s_payload[17] = (uint8_t)(1 + ((r >> 8) % 100));     // right
    s_payload[18] = (uint8_t)(128 + ((r >> 16) % 101));  // case + charging bit

    s_payloadLen = (uint8_t)sizeof(AIRPODS_TEMPLATE);
    return;
  }

  if (cat == CAT_APPLETV || cat == CAT_HOMEPOD ||
      cat == CAT_VISION || cat == CAT_SYSTEM) {

    memcpy(s_payload, NEARBY_TEMPLATE, sizeof(NEARBY_TEMPLATE));

    // Byte 13 is the Nearby Action identifier; everything else is fixed.
    s_payload[13] = nearbyAction(cat, item);

    s_payloadLen = (uint8_t)sizeof(NEARBY_TEMPLATE);
  }
}

// ----------------------------------------------------------
// Drawing helpers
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

static void drawList(const char* title, const char** names, int count) {

  char buf[20];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, title);

  snprintf(buf, sizeof(buf), "%d", count);

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  keepCursorVisible(count);

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < 3; row++) {

    int idx = s_top + row;

    if (idx >= count) {
      break;
    }

    int y = 24 + row * 14;

    if (idx == s_index) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    display.drawStr(6, y, names[idx]);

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

static void drawCategories() {

  drawList("APPLE SIM", CATEGORY_NAMES, CAT_COUNT);
}

static void drawItems() {

  int count = categoryCount(s_category);

  char title[16];

  snprintf(title, sizeof(title), "%.14s", CATEGORY_NAMES[s_category]);

  const char* names[16];

  for (int i = 0; i < count && i < 16; i++) {
    names[i] = itemName(s_category, i);
  }

  drawList(title, names, count);
}

static void drawConfirm() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(3, 9, "APPLE SIM");
  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 24, itemName(s_category, s_item));

  display.drawStr(3, 36, "BROADCAST TO NEARBY");
  display.drawStr(3, 46, "APPLE DEVICES");

  display.drawStr(3, 58, "OK=START");
  display.drawStr(70, 58, "BACK=CANCEL");

  display.sendBuffer();
}

static void drawRun() {

  char buf[24];

  unsigned long left = 0;

  if (s_running && millis() - s_startAt < BROADCAST_MS) {
    left = (BROADCAST_MS - (millis() - s_startAt) + 999) / 1000;
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(3, 9, "APPLE SIM");
  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 24, itemName(s_category, s_item));

  display.drawStr(3, 36, "BROADCASTING");

  snprintf(buf, sizeof(buf), "STOP IN %lus", left);
  display.drawStr(3, 48, buf);

  display.drawStr(3, 60, "OK/BACK=STOP");

  display.sendBuffer();
}

static void drawError() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(3, 9, "APPLE SIM");
  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 30, "ADV START FAILED");
  display.drawStr(3, 44, "CHECK SERIAL");
  display.drawStr(3, 58, "BACK=LIST");

  display.sendBuffer();
}

static void drawNotice() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(3, 9, "APPLE SIM");
  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 26, CATEGORY_NAMES[s_category]);
  display.drawStr(3, 40, "NOT IMPLEMENTED YET");
  display.drawStr(3, 54, "BACK=CATEGORIES");

  display.sendBuffer();
}

static void appDraw() {

  switch (s_view) {

    case VIEW_ITEMS:
      drawItems();
      break;

    case VIEW_CONFIRM:
      drawConfirm();
      break;

    case VIEW_RUN:
      drawRun();
      break;

    case VIEW_ERROR:
      drawError();
      break;

    case VIEW_NOTICE:
      drawNotice();
      break;

    default:
      drawCategories();
      break;
  }
}

// ----------------------------------------------------------
// Lifecycle
// ----------------------------------------------------------

static void startBroadcast() {

  buildPayload(s_category, s_item);

  if (bleAdvStart(s_payload, s_payloadLen)) {

    s_running = true;
    s_startAt = millis();
    s_view = VIEW_RUN;
  }

  else {

    s_running = false;
    s_view = VIEW_ERROR;
  }
}

static void stopBroadcast() {

  bleAdvStop();

  s_running = false;
  s_view = VIEW_ITEMS;
  s_index = s_item;
}

static void appEnter() {

  radioIdle();
  btClassicLeave();
  bleScanLeave();

  bleInitStack();

  bleAdvStop();

  s_view = VIEW_CATEGORIES;
  s_category = 0;
  s_item = 0;
  s_index = 0;
  s_top = 0;
  s_running = false;
}

static void appLeave() {

  bleAdvStop();
}

static void appLoop() {

  if (s_running && millis() - s_startAt >= BROADCAST_MS) {

    Serial.println("[applesim] auto stop");

    bleAdvStop();

    s_running = false;
    s_view = VIEW_ITEMS;
    s_index = s_item;
  }
}

static int8_t appKey(uint8_t key) {

  if (s_view == VIEW_CATEGORIES) {

    if (key == HL_KEY_UP) {

      s_index = (s_index + CAT_COUNT - 1) % CAT_COUNT;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN) {

      s_index = (s_index + 1) % CAT_COUNT;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK) {

      s_category = s_index;
      s_item = 0;
      s_index = 0;
      s_top = 0;

      s_view = (categoryCount(s_category) > 0) ? VIEW_ITEMS : VIEW_NOTICE;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_ITEMS) {

    int count = categoryCount(s_category);

    if (key == HL_KEY_UP && count > 0) {

      s_index = (s_index + count - 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_DOWN && count > 0) {

      s_index = (s_index + 1) % count;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_OK && count > 0) {

      s_item = s_index;
      s_view = VIEW_CONFIRM;

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_CATEGORIES;
      s_index = s_category;
      s_top = 0;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_CONFIRM) {

    if (key == HL_KEY_OK) {

      startBroadcast();

      return HL_KEY_HANDLED;
    }

    if (key == HL_KEY_BACK) {

      s_view = VIEW_ITEMS;
      s_index = s_item;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_RUN) {

    if (key == HL_KEY_OK || key == HL_KEY_BACK) {

      stopBroadcast();

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  if (s_view == VIEW_NOTICE) {

    if (key == HL_KEY_OK || key == HL_KEY_BACK) {

      s_view = VIEW_CATEGORIES;
      s_index = s_category;

      return HL_KEY_HANDLED;
    }

    return HL_KEY_IGNORED;
  }

  // VIEW_ERROR
  if (key == HL_KEY_OK || key == HL_KEY_BACK) {

    s_view = VIEW_ITEMS;
    s_index = s_item;

    return HL_KEY_HANDLED;
  }

  return HL_KEY_IGNORED;
}

static const hl_caps_t appCaps = { 0, 0, 0, 0 };

extern const hl_app_t hl_app_applesim;

const hl_app_t hl_app_applesim = {
  HL_ABI_VERSION,
  sizeof(hl_app_t),
  "bt.applesim",
  "Apple Sim",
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
