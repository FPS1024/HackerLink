#include "../include/app.h"

#include <WiFi.h>

// ==========================================================
// Access point mode.
//
// Why the credentials are not constants in this file: the repository is public,
// so a compiled-in WPA2 password would be known to everyone who can read the
// code - and a "change it yourself in the source" comment is ignored by most
// people who flash someone else's firmware. Generating them per board costs
// nothing and removes the whole class of problem.
//
// The password alphabet drops the characters that are easy to confuse when read
// off a 128x64 panel: 0/O, 1/I/l, 5/S, 2/Z, 8/B, 6/G.
// ==========================================================

static const char PW_ALPHABET[] = "ACDEFHJKLMNPQRTUVWXY34679";
static const int  PW_ALPHABET_LEN = (int)(sizeof(PW_ALPHABET) - 1);

static bool          running   = false;
static bool          keepAlive = false;
static unsigned long idleSince = 0;

static char ssidBuf[24] = {0};
static char passBuf[16] = {0};
static char qrBuf[96]   = {0};

// SSID suffix from the low half of the eFuse MAC: stable per board, no storage
// needed, and it makes two boards in the same room distinguishable.
static void buildSsid() {
  uint64_t mac = ESP.getEfuseMac();
  snprintf(ssidBuf, sizeof(ssidBuf), "HL32-%04X", (unsigned)(mac & 0xFFFFULL));
}

static void buildPassword() {
  for (int i = 0; i < AP_PASS_LEN; i++) {
    passBuf[i] = PW_ALPHABET[esp_random() % PW_ALPHABET_LEN];
  }
  passBuf[AP_PASS_LEN] = 0;
}

static void buildPayload() {
  // Only the characters above appear in either field, so no ';', ',' or '"'
  // escaping is needed for the QR payload grammar.
  snprintf(qrBuf, sizeof(qrBuf), "WIFI:T:WPA;S:%s;P:%s;;", ssidBuf, passBuf);
}

static void saveCredentials() {
  preferences.begin("hl32", false);
  preferences.putString("asid", ssidBuf);
  preferences.putString("apw", passBuf);
  preferences.end();
}

void apModeLoad() {

  preferences.begin("hl32", true);
  String storedSsid = preferences.getString("asid", "");
  String storedPass = preferences.getString("apw", "");
  preferences.end();

  bool dirty = false;

  if (storedSsid.length() == 0 || storedSsid.length() >= (int)sizeof(ssidBuf)) {
    buildSsid();
    dirty = true;
  }

  else {
    snprintf(ssidBuf, sizeof(ssidBuf), "%s", storedSsid.c_str());
  }

  if (storedPass.length() != AP_PASS_LEN) {
    buildPassword();
    dirty = true;
  }

  else {
    snprintf(passBuf, sizeof(passBuf), "%s", storedPass.c_str());
  }

  if (dirty) {
    saveCredentials();
    Serial.println("[AP] credentials generated for this board");
  }

  buildPayload();
}

bool apRunning() {
  return running;
}

int apClients() {

  if (!running) {
    return 0;
  }

  return WiFi.softAPgetStationNum();
}

const char* apSsid() {
  return ssidBuf;
}

const char* apPassword() {
  return passBuf;
}

const char* apQrPayload() {
  return qrBuf;
}

unsigned long apIdleSecondsLeft() {

  if (!running || apClients() > 0) {
    return 0;
  }

  unsigned long idleMs = millis() - idleSince;

  if (idleMs >= AP_IDLE_TIMEOUT_MS) {
    return 0;
  }

  return (AP_IDLE_TIMEOUT_MS - idleMs) / 1000UL;
}

void apModeStart() {

  if (running) {
    return;
  }

  // The scanner and the sniffer own the radio until they are told otherwise.
  apInfoStop();
  wifiScanLeave();

  WiFi.mode(WIFI_AP);

  if (!WiFi.softAP(ssidBuf, passBuf, AP_CHANNEL, 0, AP_MAX_CLIENTS)) {
    Serial.println("[AP] softAP() failed");
    WiFi.mode(WIFI_OFF);
    return;
  }

  WiFi.softAPsetHostname("hackerlink");

  running   = true;
  idleSince = millis();

  Serial.print("[AP] up: ");
  Serial.print(ssidBuf);
  Serial.print(" / ");
  Serial.println(passBuf);
}

void apModeStop() {

  keepAlive = false;

  if (!running) {
    return;
  }

  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);

  running = false;

  Serial.println("[AP] down");
}

void apModeToggle() {

  if (running) {
    apModeStop();
  }

  else {
    apModeStart();
  }
}

void apModeRegenerate() {

  buildPassword();
  buildPayload();
  saveCredentials();

  // Restart so the new key is actually enforced; the old one stops working now.
  if (running) {
    WiFi.softAPdisconnect(true);
    running = false;
    apModeStart();
  }

  Serial.println("[AP] password rotated");
}

void apSetKeepAlive(bool on) {

  keepAlive = on;

  if (on) {
    idleSince = millis();
  }
}

void apModePoll() {

  if (!running) {
    return;
  }

  if (WiFi.softAPgetStationNum() > 0) {
    idleSince = millis();
    return;
  }

  if (keepAlive) {
    return;
  }

  if (millis() - idleSince >= AP_IDLE_TIMEOUT_MS) {
    apModeStop();
  }
}