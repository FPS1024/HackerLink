#include "../include/app.h"

// ==========================================
// Serial helpers
// ==========================================

void printHexToSerial(const uint8_t* buffer, int length) {

  for (int i = 0; i < length; i++) {

    if (buffer[i] < 0x10) {
      Serial.print('0');
    }

    Serial.print(buffer[i], HEX);
    Serial.print(' ');
  }

  Serial.println();
}
