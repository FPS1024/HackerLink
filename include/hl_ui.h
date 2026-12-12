#ifndef HL_UI_ABI_H
#define HL_UI_ABI_H

// ==========================================================
// Presentation layer (v1.0)
//
// Kernel side: the menu tree, the key handling and every piece of business
// logic. Backend side: fonts, colours, layout, pixels.
//
// The kernel never draws. It fills a scene descriptor that says WHAT should be
// on screen - "these five rows, this one selected" - and never where a pixel
// goes. A backend turns that into pixels; swapping the backend swaps the whole
// look (and, with a second display driver, the whole panel) without touching a
// single app.
//
// Two rules keep this honest:
//
//   1. No coordinates, no fonts, no colours in a scene. If a field would only
//      make sense on a 128x64 monochrome panel, it does not belong here.
//   2. A backend that does not implement a scene kind must still show
//      something. The kernel degrades unknown kinds to HL_SC_DETAIL, so
//      HL_SC_DETAIL is the one kind every backend has to render.
//
// Plain C, fixed width integers, no C++ types across the boundary.
// ==========================================================

#include <stdint.h>

#define HL_UI_MAJOR 1
#define HL_UI_MINOR 0
#define HL_UI_VERSION ((uint32_t)HL_UI_MAJOR << 16 | (uint32_t)HL_UI_MINOR)

// Scene kinds. Values are part of the ABI: never renumber, only append.
typedef enum {
  HL_SC_NONE = 0,
  HL_SC_MENU = 1,       // scrollable list of choices with one selection
  HL_SC_LIST = 2,       // data rows: label, right-hand value, strength level
  HL_SC_DETAIL = 3,     // book-like block of text lines (mandatory fallback)
  HL_SC_BARS = 4,       // vertical bars with labels, e.g. per channel
  HL_SC_WATERFALL = 5,  // incoming column of samples appended to a history
  HL_SC_PLOT = 6,       // line graph over a series of points
  HL_SC_PROGRESS = 7,   // percentage, status text
  HL_SC_QR = 8,         // square bitmap
  HL_SC_NOTICE = 9,     // text shown as read-only prose, paginated
  HL_SC_SPLASH = 10     // startup screen: a couple of lines, nothing else
} hl_scene_kind_t;

#define HL_SCENE_BIT(k) ((uint32_t)1 << (uint32_t)(k))
#define HL_SCENE_ALL    (0xFFFFFFFFuL)

// Semantic role of a piece of text. The backend picks the font; the kernel
// never knows which one that is.
typedef enum {
  HL_TXT_PLAIN = 0,
  HL_TXT_TITLE = 1,
  HL_TXT_LABEL = 2,
  HL_TXT_VALUE = 3,
  HL_TXT_HINT = 4
} hl_text_role_t;

// Overflow hints for a text field
#define HL_TXT_ELLIPSIS 0x01  // cut the tail and append a marker
#define HL_TXT_SCROLL   0x02  // may be scrolled horizontally
#define HL_TXT_WRAP     0x04  // may wrap onto the next line

// Row emphasis for HL_SC_LIST
#define HL_ROW_DIM    0x01
#define HL_ROW_WARN   0x02
#define HL_ROW_ACCENT 0x04

typedef struct {
  uint8_t     kind;   // hl_scene_kind_t
  uint8_t     _pad0;
  uint16_t    _pad1;
  const char* title;  // may be NULL
  const char* badge;  // short right-aligned tag, may be NULL
  const char* hint;   // footer line, may be NULL
} hl_scene_head_t;

typedef struct {
  const char* const* items;
  uint16_t count;
  uint16_t selected;  // absolute index into items
  uint16_t top;       // viewport suggestion; a backend may recompute
  uint16_t _pad;
} hl_scene_menu_t;

typedef struct {
  const char* text;
  const char* value;  // right column, may be NULL
  int16_t     level;  // 0..100 strength, < 0 for none
  uint8_t     flags;  // HL_ROW_*
  uint8_t     _pad;
} hl_list_row_t;

typedef struct {
  const hl_list_row_t* rows;
  uint16_t count;
  uint16_t selected;
  uint16_t top;
  uint16_t _pad;
} hl_scene_list_t;

typedef struct {
  const char* text;
  uint8_t     role;   // hl_text_role_t
  uint8_t     flags;  // HL_TXT_*
  uint16_t    _pad;
} hl_line_t;

typedef struct {
  const hl_line_t* lines;
  uint16_t count;
  uint16_t first;     // first visible line, as a suggestion
  uint16_t page;
  uint16_t pages;
} hl_scene_detail_t;

typedef struct {
  const char* label;
  int16_t     value;
  uint8_t     peak;   // highlighted sample, 0 or 1
  uint8_t     _pad;
} hl_bar_t;

typedef struct {
  const hl_bar_t* bars;
  uint16_t count;
  int16_t  max;       // scale reference, <= 0 means auto
} hl_scene_bars_t;

typedef struct {
  const uint8_t* column;  // one sample per channel, appended per call
  uint16_t count;
  uint8_t  max;
  uint8_t  reset;         // 1 = drop the history before appending
} hl_scene_waterfall_t;

typedef struct {
  const int8_t* points;   // oldest first
  uint16_t count;
  int16_t  min;
  int16_t  max;
  int16_t  cursor;        // -1 for none
} hl_scene_plot_t;

typedef struct {
  uint8_t     percent;    // 0..100
  uint8_t     _pad;
  const char* status;     // may be NULL
  const char* detail;     // may be NULL
} hl_scene_progress_t;

typedef struct {
  const uint8_t* bits;    // packed rows, MSB is the leftmost module
  uint16_t size;          // modules per side
  uint16_t stride;        // bytes per row
} hl_scene_qr_t;

typedef struct {
  hl_scene_head_t head;
  union {
    hl_scene_menu_t      menu;
    hl_scene_list_t      list;
    hl_scene_detail_t    detail;
    hl_scene_bars_t      bars;
    hl_scene_waterfall_t waterfall;
    hl_scene_plot_t      plot;
    hl_scene_progress_t  progress;
    hl_scene_qr_t        qr;
  } u;
} hl_scene_t;

// ==========================================================
// Backend contract
// ==========================================================

typedef struct {
  uint32_t    abi;        // HL_UI_VERSION of the header it was built against
  const char* name;       // shown by the diagnostics, e.g. "stock-128x64-1bpp"
  uint16_t    width;
  uint16_t    height;
  uint8_t     depth;      // 1 = monochrome, 16 = RGB565, 24 = RGB888
  uint8_t     _pad0;
  uint16_t    _pad1;
  uint32_t    supports;   // bitmask of HL_SCENE_BIT(kind) this backend renders

  // How many list rows fit on one screen. The kernel uses this to keep the
  // selection inside the window, so a taller panel scrolls later than a short
  // one without a single line of kernel code changing.
  uint8_t (*rows_per_screen)(void);

  // Paint one scene. Must not block for long and must not push the frame;
  // flush() does that, so the kernel can batch.
  void (*draw)(const hl_scene_t* scene);

  // Push the finished frame to the panel. May be NULL for backends that push
  // inside draw().
  void (*flush)(void);
} hl_ui_backend_t;

#ifdef __cplusplus
extern "C" {
#endif

// Exactly one definition per build: the selected backend implements this.
const hl_ui_backend_t* hlUiBackend(void);

// Kernel helpers. Implemented once in src/hl_ui.cpp.
uint8_t hlUiRowsPerScreen(void);
void    hlUiDraw(const hl_scene_t* scene);

// Diagnostics: prints the active backend and the scene kinds it handles.
void    hlUiSelfTest(void);

#ifdef __cplusplus
}
#endif

#endif