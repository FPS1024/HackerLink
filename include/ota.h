#ifndef HL_OTA_H
#define HL_OTA_H

#include <Arduino.h>

// ==========================================================
// Firmware update over the access point.
//
// The page raises the board's own access point (the one from wifi_ap.cpp, same
// credentials - so it only works for someone who has joined it before) and
// serves a minimal HTTP endpoint:
//
//   http://192.168.4.1:8080/          upload form, for a browser
//   http://192.168.4.1:8080/update    POST multipart field "firmware"
//
// curl -F 'firmware=@HackerLink.ino.bin' http://192.168.4.1:8080/update
// tools/ota_upload.py does the same and prints a progress bar.
//
// The image is written straight into the inactive OTA partition by Update.h, so
// the running firmware keeps running until the last byte arrives; only then does
// the board reboot into the new one. Progress is shown on the panel as well,
// because the panel is what the person standing there is looking at.
//
// Nothing here survives leaving the page: the server stops, the access point
// goes down, and a half written image is simply never activated.
// ==========================================================

enum OtaPhase : uint8_t {
  OTA_IDLE = 0,     // page not entered
  OTA_WAITING,      // access point up, nobody joined yet
  OTA_READY,        // a client joined, waiting for the upload to start
  OTA_RECEIVING,    // image arriving
  OTA_DONE,         // image written, reboot pending
  OTA_FAILED        // aborted, see otaErrorText()
};

void otaEnter();     // page entered: raise the access point, start the server
void otaLeave();     // page left: stop the server, drop the access point
void otaPoll();      // call from loop()

OtaPhase    otaPhase();
int         otaPercent();
unsigned long otaWritten();
unsigned long otaTotal();
const char* otaErrorText();
const char* otaIp();       // "192.168.4.1"
const char* otaUrl();      // "http://192.168.4.1:8080/update"

#endif