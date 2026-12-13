#ifndef HL_REGISTRY_H
#define HL_REGISTRY_H

// ==========================================================
// Application registry and loader.
//
// The registry is the one place that knows which apps exist. A module adds
// itself with a single line in hl_registry.cpp; no page enum, no switch case,
// no menu edit. The UI only has to know how to mount by id and how to hand
// keys, time and a frame to whatever is currently mounted.
//
// The loader does four things before an app ever runs: it validates the ABI,
// it takes the radio, it starts a budget clock, and it remembers what it
// mounted so that BACK can always unwind.
// ==========================================================

#include <stdint.h>

#include "hl_app.h"

// Number of registered apps, and random access to them (menu order).
int hlAppCount(void);
const hl_app_t* hlAppAt(int index);

// Rebuild the runtime table: built-in apps followed by the descriptors the
// plugin loader built from installed manifests. Called at boot and after an
// install/remove; the built-in order is fixed, so menu positions do not move.
void hlAppRegistryRebuild(void);

// Lookup by id. Returns nullptr when unknown or when the ABI does not match.
const hl_app_t* hlAppFind(const char* id);

// Mount / unmount. mount() refuses an app whose ABI or required fields are
// wrong, and returns false without touching the UI. Mounting while another app
// is mounted unmounts it first.
bool hlAppMount(const hl_app_t* app);
void hlAppUnmount(void);

bool hlAppActive(void);

// True when the mounted app is this id: for the few UI decisions (long press
// targets, for instance) that need to ask which screen is up.
bool hlAppIs(const char* id);
const hl_app_t* hlAppCurrent(void);

// Forwarding, called from the main loop and the button handler.
void hlAppLoop(void);
void hlAppDraw(void);
bool hlAppDispatchKey(uint8_t key);

// Diagnostics: one line per app over Serial, plus the ABI the firmware carries.
void hlAppSelfTest(void);

// Human readable radio requirement, for screens and logs.
const char* hlRadioText(uint8_t mask);

#endif