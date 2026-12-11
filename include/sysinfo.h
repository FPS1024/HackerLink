#ifndef HL_SYSINFO_H
#define HL_SYSINFO_H

#include <Arduino.h>

// ==========================================================
// Flash geometry for the System Info booklet.
//
// Everything here is cached once, from sysInfoInit() in setup(), because the
// interesting number is not cheap: ESP.getSketchSize() verifies the whole image
// (it reads and hashes every byte of the running app, ~1.3 MB) so it takes
// hundreds of milliseconds. Called from a 150 ms draw loop it stalls the board
// completely - that is what used to freeze the flash page.
//
// The other half of the confusion was arithmetic: ESP.getFreeSketchSpace()
// returns the size of the *next* OTA slot, not the free space of the current
// partition, so "used + free" mixed two different things. Here the numbers are
// kept apart and named after what they actually are.
// ==========================================================

void sysInfoInit();               // setup(): read and cache the geometry

uint32_t    sysChipBytes();       // physical size, from the flash chip ID
uint32_t    sysMapBytes();        // how much the partition table covers
uint32_t    sysImageBytes();      // size of the running image
uint32_t    sysSlotBytes();       // size of one app slot, i.e. the OTA budget
const char* sysSlotLabel();       // "ota_0" etc., empty when unavailable

#endif