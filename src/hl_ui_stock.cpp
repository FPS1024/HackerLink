#include "../include/app.h"
#include "../include/hl_ui.h"

// ==========================================================
// Stock backend: 128x64 monochrome, U8g2 full frame buffer.
//
// This is the reference implementation and the one that ships. It knows two
// scene kinds so far - menu and detail - which is enough to prove the
// contract: anything else lands on the text fallback the kernel builds.
//
// Layout choices live here on purpose. The 3-row window, the 14 px row pitch,
// the 6x10 title font: all of that is presentation, not kernel state. A taller
// panel only has to change rows_per_screen() and the pitch.
// ==========================================================

#if HL_UI_BACKEND_STOCK

static const uint8_t ROWS_VISIBLE = 3;
static const int     ROW_PITCH    = 14;
static const int     SCREEN_W     = 128;
static const int     SCREEN_H     = 64;

// 6x10 gives 21 characters inside 128 px; 5x7 gives 25.
static const int CLIP_6X10 = 21;
static const int CLIP_5X7  = 25;

static void drawClipped(int x, int baseline, const char* s, int maxChars) {

  if (s == nullptr) {
    return;
  }

  char buf[32];

  int i = 0;

  for (; s[i] != '\0' && i < maxChars && i < (int)sizeof(buf) - 1; i++) {
    buf[i] = s[i];
  }

  buf[i] = '\0';

  display.drawStr(x, baseline, buf);
}

static uint8_t stockRows(void) {

  return ROWS_VISIBLE;
}

static void stockDrawMenu(const hl_scene_t* scene) {

  const hl_scene_menu_t* m = &scene->u.menu;

  if (m->count == 0) {
    return;
  }

  int top = m->top;

  if (top > m->selected) {
    top = m->selected;
  }

  if (top > (int)m->count - ROWS_VISIBLE) {
    top = (int)m->count - ROWS_VISIBLE;
  }

  if (top < 0) {
    top = 0;
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  if (scene->head.title != nullptr) {
    drawClipped(3, 10, scene->head.title, CLIP_6X10);
  }

  if (scene->head.badge != nullptr) {
    drawClipped(SCREEN_W - display.getStrWidth(scene->head.badge) - 2, 10,
                scene->head.badge, 8);
  }

  display.drawHLine(0, 13, SCREEN_W);

  for (int row = 0; row < ROWS_VISIBLE; row++) {

    int idx = top + row;

    if (idx < 0 || idx >= (int)m->count) {
      break;
    }

    int y = 24 + row * ROW_PITCH;

    if (idx == (int)m->selected) {
      display.drawBox(1, y - 9, 126, 12);
      display.setDrawColor(0);
    }

    drawClipped(6, y, m->items[idx], CLIP_6X10);

    display.setDrawColor(1);
  }

  display.setFont(u8g2_font_5x7_tf);

  if (top > 0) {
    display.drawStr(110, 63, "^");
  }

  if (top + ROWS_VISIBLE < (int)m->count) {
    display.drawStr(120, 63, "v");
  }
}

// The floor every backend must implement, and the target of the kernel's
// degradation path.
static void stockDrawDetail(const hl_scene_t* scene) {

  const hl_scene_detail_t* d = &scene->u.detail;

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  int y = 10;

  if (scene->head.title != nullptr) {
    drawClipped(3, y, scene->head.title, CLIP_6X10);

    if (scene->head.badge != nullptr) {
      drawClipped(SCREEN_W - display.getStrWidth(scene->head.badge) - 2, y,
                  scene->head.badge, 8);
    }

    display.drawHLine(0, 13, SCREEN_W);

    y = 24;
  } else {
    y = 12;
  }

  int first = d->first;

  for (int i = first; i < (int)d->count; i++) {

    const hl_line_t* line = &d->lines[i];

    if (line->text == nullptr) {
      continue;
    }

    if (line->role == HL_TXT_HINT) {
      display.setFont(u8g2_font_5x7_tf);
      drawClipped(3, y, line->text, CLIP_5X7);
      display.setFont(u8g2_font_6x10_tf);
    } else {
      drawClipped(3, y, line->text, CLIP_6X10);
    }

    y += 11;

    if (y > SCREEN_H - 4) {
      break;
    }
  }
}

static void stockDraw(const hl_scene_t* scene) {

  switch (scene->head.kind) {

    case HL_SC_MENU:
      stockDrawMenu(scene);
      break;

    case HL_SC_DETAIL:
      stockDrawDetail(scene);
      break;

    default:
      // The kernel never routes an unsupported kind here; if it ever does,
      // leave the previous frame alone rather than flashing garbage.
      break;
  }
}

static void stockFlush(void) {

  display.sendBuffer();
}

static const hl_ui_backend_t STOCK_BACKEND = {
  HL_UI_VERSION,
  "stock-128x64-1bpp",
  SCREEN_W,
  SCREEN_H,
  1,
  0,
  0,
  HL_SCENE_BIT(HL_SC_MENU) | HL_SCENE_BIT(HL_SC_DETAIL),
  stockRows,
  stockDraw,
  stockFlush
};

const hl_ui_backend_t* hlUiBackend(void) {

  return &STOCK_BACKEND;
}

#endif