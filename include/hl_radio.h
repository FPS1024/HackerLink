#ifndef HL_RADIO_STATUS_H
#define HL_RADIO_STATUS_H

#include <stdint.h>

// ==========================================================
// Radio activity ABI.
//
// The application ABI says what a screen *asked* for (hl_app_t.radio). This
// header says what is actually running right now, which is what a scheduler,
// a log line or an LED needs.
//
// The ids are a wire format (persisted settings, plugins, LED backends):
// append only, never renumber.
//
//   0  none
//   1  Wi-Fi
//   2  Bluetooth (BLE, classic inquiry or a GATT connection)
//   3  Sub-GHz (CC1101 receive or transmit)
//   4  IR        (reserved; no module yet)
//   5  NFC       (reserved; no module yet)
// ==========================================================

typedef enum {
  HL_RADIO_ID_NONE = 0,
  HL_RADIO_ID_WIFI = 1,
  HL_RADIO_ID_BT = 2,
  HL_RADIO_ID_SUBGHZ = 3,
  HL_RADIO_ID_IR = 4,
  HL_RADIO_ID_NFC = 5,
  HL_RADIO_ID_COUNT
} hl_radio_id_t;

#define HL_RADIO_ID_BIT(id) (1uL << (uint32_t)(id))

// Every front end that is active right now, as bits indexed by the ids above.
// One radio at a time is the design, but a mask lets a caller see a conflict
// instead of silently picking a winner.
uint32_t hlRadioActiveMask(void);

// The single active id, or 0 when nothing is in use. When the mask has more
// than one bit (a bug, not a feature), the lowest id wins and
// hlRadioConflict() returns true.
uint8_t hlRadioActiveId(void);

bool hlRadioActive(uint8_t id);
bool hlRadioConflict(void);

const char* hlRadioIdText(uint8_t id);

#endif
