#include "../include/app.h"

// ==========================================================
// Radio activity LEDs.
//
// hlLedPoll() is the whole policy: compare the current radio mask with the
// last one, and only touch the pins when it changed. A LED that is already on
// stays on without a digitalWrite every pass.
// ==========================================================

#if HL_ENABLE_LED

static const int LED_PINS[HL_LED_COUNT] = {
  -1,               // HL_LED_NONE
  LED_PIN_WIFI,
  LED_PIN_BT,
  LED_PIN_SUBGHZ,
  LED_PIN_IR,
  LED_PIN_NFC
};

static uint32_t lastMask = 0xFFFFFFFFu;

void hlLedInit() {

  for (int id = 1; id < HL_LED_COUNT; id++) {

    int pin = LED_PINS[id];

    if (pin < 0) {
      continue;
    }

    pinMode(pin, OUTPUT);

    // Start dark regardless of polarity.
    digitalWrite(pin, LED_ACTIVE_HIGH ? LOW : HIGH);
  }

  lastMask = 0xFFFFFFFFu;   // force the first poll to program the pins
}

void hlLedSet(uint8_t led, bool on) {

  if (led == HL_LED_NONE || led >= HL_LED_COUNT) {
    return;
  }

  int pin = LED_PINS[led];

  if (pin < 0) {
    return;
  }

  bool level = LED_ACTIVE_HIGH ? on : !on;

  digitalWrite(pin, level ? HIGH : LOW);
}

void hlLedAllOff() {

  for (int id = 1; id < HL_LED_COUNT; id++) {
    hlLedSet((uint8_t)id, false);
  }
}

void hlLedPoll() {

  uint32_t mask = hlRadioActiveMask();

  if (mask == lastMask) {
    return;
  }

  lastMask = mask;

  Serial.printf("[radio] mask=%u id=%u (%s)\n",
                (unsigned)mask,
                (unsigned)hlRadioActiveId(),
                hlRadioIdText(hlRadioActiveId()));

  for (int id = 1; id < HL_LED_COUNT; id++) {

    hlLedSet((uint8_t)id, (mask & HL_RADIO_ID_BIT(id)) != 0);
  }
}

#else   // HL_ENABLE_LED

void hlLedInit() {}
void hlLedPoll() {}
void hlLedSet(uint8_t, bool) {}
void hlLedAllOff() {}

#endif  // HL_ENABLE_LED
