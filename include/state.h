#ifndef HL_STATE_H
#define HL_STATE_H

#include <Arduino.h>
#include "config.h"
#include "types.h"

// ==========================================================
// Mutable global state.
// C++17 inline variables: defined once in the header and shared by every
// translation unit (the linker merges the weak symbols).
// Sections below note which module owns each group.
// ==========================================================

// ---- Band / auto scan (radio.cpp, ook.cpp) ----
inline int      bandIndex = BAND_DEFAULT;   // current band index
inline bool     autoScan = true;            // auto scan enabled
inline unsigned long lastHopMs = 0;         // time of the last band hop
inline unsigned long bandLockUntil = 0;     // band is locked until this time

// ---- OOK diagnostics (ook.cpp) ----
inline uint32_t armCount = 0;               // total rawArm() calls
inline uint32_t noiseResets = 0;            // noise watchdog triggers
inline uint32_t edgesAtLastStore = 0;       // edge count at the last stored burst
inline int      lastRssi = -127;
inline unsigned long lastNoiseMs = 0;
inline volatile unsigned long lastEdgeMs = 0;

// ---- Raw capture, shared with the ISR ----
inline volatile bool     rawArmed = false;
inline volatile bool     rawHaveEdge = false;
inline volatile uint32_t rawLastUs = 0;
inline volatile uint16_t ringHead = 0;
inline volatile uint32_t ringEdges = 0;
inline volatile uint16_t ringBuf[RAW_RING];

// ---- Records ----
inline RawFrame frames[MAX_FRAMES];
inline int      frameCount = 0;
inline int      selectedFrame = 0;
inline uint32_t totalRawFrames = 0;

// ---- Replay settings ----
inline uint8_t  replayTimes = 3;    // how often a burst is replayed
inline uint16_t replayGapMs = 20;   // silence between two replays
inline int      txSetIndex = 0;     // selected row on the settings page

// ---- Packet mode ----
inline byte rxBuffer[PKT_MAX];
inline int  currentRSSI = -100;
inline byte currentMARC = 0;
inline bool radioOK = false;

inline int     lastPacketRSSI = 0;
inline int     lastPacketLength = 0;
inline uint8_t lastPacketData[PAYLOAD_KEEP] = {0, 0, 0, 0, 0, 0};

inline uint32_t txCount = 0;
inline uint8_t  lastTxLength = 0;
inline uint8_t  lastTxBytes[6] = {0, 0, 0, 0, 0, 0};
inline uint16_t txCounter = 0;

// ---- Energy detector ----
inline bool eventLatched = false;
inline int  confirmCounter = 0;
inline unsigned long belowThresholdSince = 0;

// ---- Timing ----
inline unsigned long lastSample = 0;
inline unsigned long lastDraw = 0;

// ---- Storage ----
inline Preferences  preferences;
inline CaptureEvent captureLog[CAPTURE_SIZE];
inline int      captureCount = 0;
inline int      selectedCapture = 0;
inline uint32_t totalCaptures = 0;
inline uint32_t packetsReceived = 0;

// ---- Radio mode and page ----
inline RadioMode radioMode = RMODE_OFF;
inline Page      currentPage = MENU_PAGE;
inline bool      splashActive = true;
inline bool      qrDrawn = false;        // QR bitmap already built for this visit

// ---- Menu (menu.cpp) ----
inline MenuId currentMenu = MENU_MAIN;
inline int    menuIndex = 0;
inline int    menuTop = 0;              // first visible row of the 3-row window
inline int    menuSavedIndex[MENU_COUNT] = {0};  // per-level cursor memory
inline int    menuSavedTop[MENU_COUNT]   = {0};
inline const char* placeholderLabel = "";        // title of the stub screen

// ---- Pages that keep their own cursor ----
inline uint8_t sysInfoPage = 0;   // page of the System Info booklet

inline uint8_t aboutView = 0;     // 0 = build info, 1 = notice of use
inline uint8_t aboutTop = 0;      // first notice line on screen
inline int     wifiApIndex = 0;   // cursor of the Wi-Fi list
inline int     wifiApTop = 0;     // first visible row of the Wi-Fi list
inline uint8_t apInfoPage = 0;    // sub-page of the beacon view
inline int     bleIndex = 0;      // cursor of the BLE list
inline int     bleTop = 0;        // first visible row of the BLE list
inline int     btIndex = 0;       // cursor of the classic inquiry list
inline int     btTop = 0;         // first visible row of that list
inline uint8_t bleDevPage = 0;    // sub-page of the BLE detail view
inline uint8_t bleDevAddr[6] = {0, 0, 0, 0, 0, 0};   // device the detail shows
inline bool    bleDevSet = false;

// ---- Module behaviour switches ----
inline bool captureEnabled = true;   // false while the monitor-only entry is open

// ---- Buttons ----
inline bool buttonState[4] = {
  HIGH, HIGH, HIGH, HIGH
};

inline bool lastButtonReading[4] = {
  HIGH, HIGH, HIGH, HIGH
};

inline unsigned long lastDebounce[4] = {
  0, 0, 0, 0
};

inline unsigned long okPressStarted = 0;
inline bool okLongPressHandled = false;
inline unsigned long backPressStarted = 0;
inline bool backLongPressHandled = false;

#endif