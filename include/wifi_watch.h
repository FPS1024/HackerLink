#ifndef HL_WIFI_WATCH_H
#define HL_WIFI_WATCH_H

#include <Arduino.h>

// ==========================================================
// Intrusion watch: deauthentication / disassociation monitor.
//
// A deauth frame is how an access point evicts a client - and how an attacker
// evicts everybody else's clients. A handful per minute is normal; a burst
// aimed at one BSSID, or broadcast to every client on it, is what a wireless
// denial-of-service looks like from the outside.
//
// Receive only. The radio walks channels 1-13, because the attacker picks the
// channel the target is on and the flood itself is repeated often enough to be
// caught on the next pass.
// ==========================================================

const int WATCH_MAX_SOURCES = 8;    // transmitters remembered
const int WATCH_WINDOW_SEC  = 10;   // rolling rate window

struct WatchSource {
  uint8_t  addr[6];       // transmitter (address 2): AP or attacker
  uint8_t  victim[6];     // last destination (address 1)
  uint8_t  bssid[6];      // last address 3
  uint8_t  channel;
  uint8_t  lastReason;    // 802.11 reason code
  uint8_t  lastSubtype;   // 10 disassociation, 12 deauthentication
  bool     broadcast;     // saw at least one broadcast deauth
  uint32_t lastSeen;
  uint16_t count;         // since the counters were reset
};

void watchEnter();
void watchLeave();
void watchPoll();               // call from loop()

bool watchRunning();             // true while the monitor owns the Wi-Fi front end
int  watchChannel();            // 1-13, the channel being watched now

uint32_t watchDeauthTotal();    // since reset
uint32_t watchDisassocTotal();
uint16_t watchWindowFrames();   // within the rolling window
uint8_t  watchStatus();         // 0 clear, 1 watch, 2 alert

int  watchCount();
const WatchSource* watchAt(int i);   // busiest first

void watchReset();

const char* watchReasonText(uint8_t reason);

#endif
