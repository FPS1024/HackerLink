#ifndef HL_TYPES_H
#define HL_TYPES_H

#include <Arduino.h>
#include "config.h"

// ==========================================================
// Data types shared by every module
// ==========================================================

// Energy / packet event shown in Signal Monitor
enum EventType : uint8_t {
  EVENT_ENERGY = 0,
  EVENT_PACKET = 1
};

struct CaptureEvent {
  uint32_t uptimeSeconds;
  int16_t  rssi;
  uint32_t sequence;
  uint8_t  type;
  uint8_t  length;
  uint8_t  data[PAYLOAD_KEEP];
};

// One OOK record is a whole burst of edges, copied verbatim (never split
// into frames).
struct RawFrame {
  uint16_t edges[MAX_EDGES];
  uint16_t count;
  uint16_t period;
  uint16_t repeats;
  uint8_t  label;      // 0 = unnamed, the list then shows the decoded code
  uint8_t  band;       // band index used while recording; replay switches to it
};

enum RadioMode {
  RMODE_OFF = 0,
  RMODE_PKT_RX,
  RMODE_OOK_RX,
  RMODE_OOK_TX
};

enum Page {
  MENU_PAGE,          // any menu level; which one is in currentMenu
  PAGE_NONE,          // entry that only opens a submenu
  OOK_RX_PAGE,
  OOK_LIST_PAGE,
  TX_SET_PAGE,
  LABEL_PAGE,
  FRAME_DELETE_PAGE,
  LISTENING_PAGE,
  CAPTURE_LOG_PAGE,
  DELETE_CONFIRM_PAGE,
  TRANSMIT_PAGE,
  ABOUT_PAGE,
  DEVICE_MANAGER_PAGE,
  PLACEHOLDER_PAGE,
  OTA_PAGE,            // firmware upload over the access point

  // Owned by the app registry: whichever app is mounted draws this page and
  // receives its keys. Nothing else distinguishes one app screen from another,
  // which is what keeps this enum from growing every time a module is added.
  APP_PAGE
};

#endif