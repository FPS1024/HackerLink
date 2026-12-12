#ifndef HL_LEGAL_H
#define HL_LEGAL_H

// ==========================================================
// Notice of use.
//
// The text below is compiled into the image, not fetched from anywhere and not
// compiled out by a release build: About reads it, main.cpp prints it at boot,
// and hlLegalHash() walks every byte of it. That last part is the reason it
// cannot be dropped by the linker even under --gc-sections: a string that is
// only ever assigned to a pointer may be collected, a string whose bytes are
// summed cannot.
//
// The hash is a fingerprint of the exact wording in this build. Two devices
// showing different numbers are not running the same notice, which is the
// useful property when someone asks what the firmware told them.
//
// This file states the position; it does not, and cannot, transfer liability
// away from whoever uses the device. That is what the licence is for, and a
// notice is not a contract.
// ==========================================================

#include <stdint.h>

#define HL_LEGAL_VERSION "1"

// Newline separated, every line short enough for the 5x7 font on a 128 px
// display so the About screen can render it without wrapping logic.
extern const char HL_LEGAL_TEXT[];

int hlLegalLines(void);

// Pointer straight into flash. Never nullptr for a valid index.
const char* hlLegalLine(int index);

// FNV-1a over HL_LEGAL_TEXT including the terminator-free length.
uint32_t hlLegalHash(void);

// One line on Serial plus the hash. Called once from setup().
void hlLegalBoot(void);

#endif