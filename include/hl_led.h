#ifndef HL_LED_H
#define HL_LED_H

#include <stdint.h>

// ==========================================================
// Radio activity LEDs.
//
// One LED per front end, lit while hlRadioActiveMask() says that front end is
// in use. The behaviour is deliberately the PSP's Memory Stick light: steady
// on while the radio works, off when it is idle.
//
// The ids match hl_radio_id_t, so a plugin or a log can say "radio 2" and the
// LED module does not need a second translation table.
//
// Wiring lives in config.h (LED_PIN_WIFI, LED_PIN_BT, ...). A pin of -1 means
// that LED is not fitted; with every pin -1 the whole module is a no-op and
// costs one comparison per loop.
// ==========================================================

typedef enum {
  HL_LED_NONE = 0,
  HL_LED_WIFI = 1,
  HL_LED_BT = 2,
  HL_LED_SUBGHZ = 3,
  HL_LED_IR = 4,
  HL_LED_NFC = 5,
  HL_LED_COUNT
} hl_led_id_t;

void hlLedInit();          // setup(): configure the fitted pins, all off
void hlLedPoll();          // loop(): follow the radio activity mask
void hlLedSet(uint8_t led, bool on);
void hlLedAllOff();

#endif
