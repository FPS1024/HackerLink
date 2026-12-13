#ifndef HL_WIFI_PROBE_H
#define HL_WIFI_PROBE_H

#include <Arduino.h>

// ==========================================================
// Client radar: probe-request sniffer.
//
// A phone that is looking for a network broadcasts a probe request carrying
// the SSID it wants (or an empty SSID, which means "anything"). This is the
// one Wi-Fi frame that names the client rather than the access point, so it is
// what a client list has to be built from.
//
// Receive only. The radio hops the thirteen channels because a client probes
// on the channel it last used, and a single parked channel would miss most of
// them.
// ==========================================================

const int PROBE_MAX       = 16;   // clients kept in the table
const int PROBE_SSID_MAX  = 4;    // directed SSIDs remembered per client
const int PROBE_SSID_LEN  = 17;   // 16 bytes + terminator

struct ProbeClient {
  uint8_t  addr[6];
  int8_t   rssi;
  uint8_t  channel;
  uint16_t probes;          // probe requests heard from this address
  uint32_t firstSeen;       // millis()
  uint32_t lastSeen;
  uint8_t  ssidCount;
  bool     wildcard;        // sent at least one empty-SSID probe
  char     ssids[PROBE_SSID_MAX][PROBE_SSID_LEN];
};

void probeEnter();
void probeLeave();
void probePoll();          // call from loop()

bool probeRunning();
int  probeChannel();       // 1-13, the channel being watched right now

int  probeCount();
const ProbeClient* probeAt(int i);   // strongest first

void probeReset();         // drop the table, keep scanning

#endif
