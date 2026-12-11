#ifndef HL_WIFI_AP_H
#define HL_WIFI_AP_H

#include <Arduino.h>

// ==========================================================
// Access point mode: the board raises its own 2.4 GHz network.
//
// There is no uplink, so this is not an internet hotspot - it is a local link
// between the board and a phone or laptop, the transport a future web UI, file
// transfer or OTA update would ride on.
//
// Credentials are generated on the very first boot (random password from the
// hardware RNG, SSID suffix taken from the eFuse MAC) and kept in NVS. Nothing
// usable is compiled in, so publishing the source does not publish a password,
// and two boards never share one.
//
// The Wi-Fi radio is shared with the scanner and the beacon sniffer: only one of
// them can be up at a time, and ui.cpp's gotoPage() tears them down on exit.
// ==========================================================

void apModeLoad();            // setup(): load or create the credentials
void apModePoll();            // loop(): client count and idle timeout

void apModeStart();
void apModeStop();
void apModeToggle();

// New random password. Dropped clients have to rejoin with the one on screen.
void apModeRegenerate();

// Suspends the idle shutdown. The OTA page needs the access point to stay up
// while a laptop is being connected, which can take a few minutes.
void apSetKeepAlive(bool on);

bool        apRunning();
int         apClients();
const char* apSsid();
const char* apPassword();

// "WIFI:T:WPA;S:<ssid>;P:<pass>;;" - what the join QR encodes.
const char* apQrPayload();

// Seconds until the idle timeout shuts the access point down, 0 when a client
// is connected (the counter only runs while nobody is using it).
unsigned long apIdleSecondsLeft();

#endif