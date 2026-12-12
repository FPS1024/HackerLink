#ifndef HL_APP_ABI_H
#define HL_APP_ABI_H

// ==========================================================
// HackerLink application ABI  -  v1.0
//
// This is the only surface an application is allowed to touch. Everything an
// app relies on lives here, in C linkage, built from fixed width integers and
// plain function pointers.
//
// Why C linkage and no C++ types: a name mangled by gnu++17 today may not be
// mangled the same way by the toolchain shipped next year, and String,
// std::vector and even a bare bool inside a struct carry ABI that changes with
// every core upgrade. A blob built against yesterday's firmware has to mount on
// today's, so nothing in this header may move once it has shipped.
//
// Versioning rules
//   * HL_ABI_MAJOR: bumped when an existing field changes meaning, moves or is
//     removed. A loader must refuse a major it does not know.
//   * HL_ABI_MINOR: bumped when fields are only appended at the end and the
//     reserved slots shrink. An old loader accepts a new app as long as
//     struct_size covers the fields that loader actually reads.
//   * struct_size is therefore mandatory, and the reserved tail is the room
//     that makes appending possible without a major bump.
// ==========================================================

#include <stddef.h>
#include <stdint.h>

#define HL_ABI_MAJOR 1
#define HL_ABI_MINOR 0
#define HL_ABI_VERSION ((uint32_t)(((uint32_t)HL_ABI_MAJOR << 16) | (uint32_t)HL_ABI_MINOR))

// Longest identifier and title an app may carry. Ids are persisted (favourites,
// per-app settings), so they are a wire format: never rename one after release.
#define HL_APP_ID_MAX 24
#define HL_APP_TITLE_MAX 20

// Radio front ends. The ESP32 owns one radio, so an app declares what it needs
// and the loader shuts down everything else before calling enter(). Combinations
// are a bitmask, but only one bit is meaningful today: Wi-Fi and Bluetooth share
// the controller, and neither can run beside CC1101 for long without the
// coexistence timers eating the sub-GHz capture.
#define HL_RADIO_NONE 0x00u
#define HL_RADIO_SUBGHZ 0x01u
#define HL_RADIO_WIFI 0x02u
#define HL_RADIO_BT 0x04u

// Keys, in the same order the UI already produces them.
typedef enum {
  HL_KEY_UP = 0,
  HL_KEY_DOWN = 1,
  HL_KEY_BACK = 2,
  HL_KEY_OK = 3
} hl_key_t;

// What the app returns from key(): handled, or not mine. An unhandled BACK makes
// the loader leave the app, which is the only navigation an app gets for free.
#define HL_KEY_IGNORED 0
#define HL_KEY_HANDLED 1

// Declared cost of an app. Not enforced by hardware, enforced by the monitor:
// the loader measures loop() against loop_budget_ms and reports the first
// offender instead of silently dropping frames.
typedef struct {
  uint16_t stack_bytes;    // 0 = the 8 KB loop task stack is enough
  uint16_t heap_bytes;     // expected peak heap use, for the capacity page
  uint16_t loop_budget_ms; // 0 = 50 ms default
  uint16_t _reserved0;
} hl_caps_t;

enum {
  HL_APPF_HIDDEN = 0x01,      // not listed in the menu, still callable by id
  HL_APPF_EXPERIMENTAL = 0x02 // shown with a marker, may change without notice
};

// The application descriptor. Field order is the ABI: append only, never
// reorder, never change a type. Hands off everything below `caps`.
typedef struct {
  uint32_t abi;        // HL_ABI_VERSION the app was compiled against
  uint32_t struct_size; // sizeof(hl_app_t) in the builder's headers
  const char* id;       // "subghz.monitor" - stable, persisted
  const char* title;    // menu label
  const hl_caps_t* caps;

  void (*enter)(void);  // called once, radio already reserved for this app
  void (*leave)(void);  // called once, before the radio is handed back
  void (*loop)(void);   // optional, every pass of the main loop
  int8_t (*key)(uint8_t k); // optional, return HL_KEY_HANDLED if consumed
  void (*draw)(void);   // required, renders the whole 128x64 frame

  uint8_t radio; // HL_RADIO_*
  uint8_t flags; // HL_APPF_*

  // Room for v1.x. An app compiled against 1.0 leaves these zero, and a loader
  // reading 1.2 knows the remaining bytes were never written by this builder.
  void* _reserved[6];
} hl_app_t;

// The smallest struct a v1.0 loader may safely read. Anything shorter is from a
// different ABI generation and is rejected rather than misread.
#define HL_APP_MIN_SIZE ((uint32_t)offsetof(hl_app_t, _reserved))

#endif  // HL_APP_ABI_H