// ==========================================================
// Notice of use, compiled into the image.
//
// One literal, newline separated. The About screen indexes it line by line and
// setup() hashes it, so the bytes are referenced from code and stay in .rodata
// no matter how the linker is asked to strip unused data.
// ==========================================================

#include "../include/app.h"
#include "../include/legal.h"

const char HL_LEGAL_TEXT[] =
  "HACKERLINK HL-32\n"
  "RADIO RESEARCH TOOL\n"
  "\n"
  "Three things only:\n"
  "drivers, a scheduler,\n"
  "an app interface.\n"
  "\n"
  "Nothing transmits on its\n"
  "own. Every transmission\n"
  "starts at a key press.\n"
  "\n"
  "What you transmit, and\n"
  "where, is your decision\n"
  "and your responsibility.\n"
  "\n"
  "Radio use is regulated.\n"
  "The rules that apply to\n"
  "you are yours to check.\n"
  "\n"
  "Provided as is, with no\n"
  "warranty. The authors\n"
  "accept no liability for\n"
  "misuse, interference,\n"
  "damage or legal\n"
  "consequences.\n"
  "\n"
  "Full text: DISCLAIMER.md\n"
  "Licence: MIT\n";

// Decoded once: no allocation, no copy, just a pointer to the first line.
static const char* lineStart(int index) {

  if (index < 0) {
    return nullptr;
  }

  const char* p = HL_LEGAL_TEXT;

  for (int i = 0; i < index; i++) {

    while (*p != 0 && *p != '\n') {
      p++;
    }

    if (*p == 0) {
      return nullptr;   // past the end
    }

    p++;                // skip the newline
  }

  return p;
}

int hlLegalLines(void) {

  int n = 1;   // a text without newlines is still one line

  for (const char* p = HL_LEGAL_TEXT; *p != 0; p++) {

    if (*p == '\n') {
      n++;
    }
  }

  // The literal ends with '\n', which terminates the last line rather than
  // starting an empty one.
  return (HL_LEGAL_TEXT[0] != 0 &&
          HL_LEGAL_TEXT[strlen(HL_LEGAL_TEXT) - 1] == '\n') ? n - 1 : n;
}

const char* hlLegalLine(int index) {

  return lineStart(index);
}

// FNV-1a, 32 bit. Short, stable across toolchains, and good enough to tell two
// wordings apart - this is a fingerprint, not a signature.
uint32_t hlLegalHash(void) {

  uint32_t h = 2166136261u;

  for (const char* p = HL_LEGAL_TEXT; *p != 0; p++) {

    h ^= (uint8_t)*p;
    h *= 16777619u;
  }

  return h;
}

void hlLegalBoot(void) {

  Serial.printf("[legal] notice v%s, %u bytes, %d lines, hash %08X\n",
                HL_LEGAL_VERSION,
                (unsigned)strlen(HL_LEGAL_TEXT),
                hlLegalLines(),
                (unsigned)hlLegalHash());

  // First line, so the boot log itself carries the statement rather than only a
  // pointer to where it lives.
  Serial.print("[legal] ");
  Serial.println(hlLegalLine(0));
  Serial.print("[legal] ");
  Serial.println(hlLegalLine(1));
}