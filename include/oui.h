#ifndef HL_OUI_H
#define HL_OUI_H

#include <stdint.h>

// ==========================================================
// A small OUI table.
//
// Promiscuous mode hands over raw MAC addresses, and a bare hex string tells
// nobody anything. The first three bytes name the vendor, so a table of the
// prefixes people actually meet is enough to turn "3C:07:54:..." into "APPLE".
//
// This is a convenience lookup, not an authority: an unknown prefix returns
// "?", and a locally administered address (bit 1 of the first byte) is what a
// phone with MAC randomisation looks like, so the caller checks that first.
// ==========================================================

const char* ouiVendor(const uint8_t* mac);   // "?" when the prefix is unknown

// True for a locally administered address: random, or set by the operating
// system rather than burned into the radio.
bool ouiRandomMac(const uint8_t* mac);

#endif
