#include "../include/app.h"
#include "../include/hl_ui.h"

// ==========================================================
// Presentation kernel.
//
// Owns the one rule a backend cannot be trusted with: if a scene kind is not
// implemented, the user still has to see something. Everything else is the
// backend's business.
// ==========================================================

static const char* const KIND_NAMES[] = {
  "none", "menu", "list", "detail", "bars",
  "waterfall", "plot", "progress", "qr", "notice", "splash"
};

static const int KIND_COUNT = sizeof(KIND_NAMES) / sizeof(KIND_NAMES[0]);

// Reused by the fallback path only, never held across a call.
static hl_scene_t  s_fbScene;
static hl_line_t   s_fbLines[4];
static char        s_fbKind[24];

static const char* kindName(uint8_t kind) {

  if (kind < KIND_COUNT) {
    return KIND_NAMES[kind];
  }

  return "unknown";
}

uint8_t hlUiRowsPerScreen(void) {

  const hl_ui_backend_t* be = hlUiBackend();

  if (be == nullptr || be->rows_per_screen == nullptr) {
    return 3;
  }

  uint8_t rows = be->rows_per_screen();

  return (rows == 0) ? 3 : rows;
}

// Turns any scene into a text block: title, then what it was, then the hint.
// This is the promised degradation - a backend that only knows HL_SC_DETAIL
// still shows a readable screen for scenes it has never heard of.
static void buildFallback(const hl_scene_t* scene, hl_scene_t* out) {

  int n = 0;

  s_fbKind[0] = '[';

  const char* name = kindName(scene->head.kind);

  int i = 1;

  for (; name[i - 1] != '\0' && i < (int)sizeof(s_fbKind) - 2; i++) {
    s_fbKind[i] = name[i - 1];
  }

  s_fbKind[i]     = ']';
  s_fbKind[i + 1] = '\0';

  s_fbLines[n].text  = (scene->head.title != nullptr) ? scene->head.title : s_fbKind;
  s_fbLines[n].role  = HL_TXT_TITLE;
  s_fbLines[n].flags = 0;
  n++;

  if (scene->head.title != nullptr) {
    s_fbLines[n].text  = s_fbKind;
    s_fbLines[n].role  = HL_TXT_PLAIN;
    s_fbLines[n].flags = 0;
    n++;
  }

  if (scene->head.badge != nullptr) {
    s_fbLines[n].text  = scene->head.badge;
    s_fbLines[n].role  = HL_TXT_VALUE;
    s_fbLines[n].flags = 0;
    n++;
  }

  if (scene->head.hint != nullptr) {
    s_fbLines[n].text  = scene->head.hint;
    s_fbLines[n].role  = HL_TXT_HINT;
    s_fbLines[n].flags = 0;
    n++;
  }

  *out = hl_scene_t();

  out->head = scene->head;
  out->head.kind = HL_SC_DETAIL;

  out->u.detail.lines  = s_fbLines;
  out->u.detail.count  = (uint16_t)n;
  out->u.detail.first  = 0;
  out->u.detail.page   = 0;
  out->u.detail.pages  = 0;
}

void hlUiDraw(const hl_scene_t* scene) {

  if (scene == nullptr) {
    return;
  }

  const hl_ui_backend_t* be = hlUiBackend();

  if (be == nullptr || be->draw == nullptr) {
    return;
  }

  if ((be->abi >> 16) != HL_UI_MAJOR) {
    return;
  }

  uint8_t kind = scene->head.kind;

  bool handled = (kind > 0 && kind < 32) &&
                 ((be->supports & HL_SCENE_BIT(kind)) != 0);

  if (handled) {
    be->draw(scene);
  } else {
    buildFallback(scene, &s_fbScene);
    be->draw(&s_fbScene);
  }

  if (be->flush != nullptr) {
    be->flush();
  }
}

void hlUiSelfTest(void) {

  const hl_ui_backend_t* be = hlUiBackend();

  if (be == nullptr) {
    Serial.println("[ui] no backend");
    return;
  }

  Serial.printf("[ui] backend %s, %ux%u, depth %u, abi %u.%u\n",
                (be->name != nullptr) ? be->name : "?",
                be->width, be->height, be->depth,
                (unsigned)(be->abi >> 16), (unsigned)(be->abi & 0xFFFF));

  Serial.printf("[ui] rows per screen: %u\n", (unsigned)hlUiRowsPerScreen());

  Serial.print("[ui] scenes:");

  for (int k = 1; k < KIND_COUNT; k++) {
    if (be->supports & HL_SCENE_BIT(k)) {
      Serial.printf(" %s", KIND_NAMES[k]);
    }
  }

  Serial.println();
}