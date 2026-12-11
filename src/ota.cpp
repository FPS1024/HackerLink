#include "../include/app.h"

#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>

// ==========================================================
// OTA over the access point.
//
// Deliberately small: one GET page with a file input for a browser, one POST
// endpoint for scripts. No authentication beyond WPA2 - whoever can join the
// access point can flash the board, and joining needs the per-board password
// from wifi_ap.cpp. That is the whole security model, and it is the same one
// the first boot already had: physical possession has always been enough.
//
// Update.h writes the incoming image into the inactive OTA slot. If the upload
// is cut off, that slot is simply left unbootable and the current firmware keeps
// running, which is why aborting is safe.
// ==========================================================

static WebServer server(OTA_PORT);

static OtaPhase phase = OTA_IDLE;
static bool      serverStarted = false;
static bool      routesReady   = false;

static unsigned long writtenBytes = 0;
static unsigned long totalBytes   = 0;
static unsigned long restartAt    = 0;

static char errorText[48] = "";
static char ipBuf[20]     = "";
static char urlBuf[48]    = "";

static const char PAGE_ROOT[] PROGMEM =
  "<!doctype html><meta charset=utf-8>"
  "<meta name=viewport content='width=device-width,initial-scale=1'>"
  "<style>body{font-family:monospace;background:#111;color:#eee;padding:24px}"
  "h3{font-weight:600}input,button{font:inherit;margin-top:12px}"
  "code{color:#8fd}</style>"
  "<h3>HACKERLINK OTA</h3>"
  "<form method=POST action=/update enctype=multipart/form-data>"
  "<div><input type=file name=firmware accept=.bin></div>"
  "<button>Upload .bin</button></form>"
  "<p>or from a shell:<br>"
  "<code>curl -F 'firmware=@HackerLink.ino.bin' ";

static const char PAGE_TAIL[] PROGMEM = "/update</code></p>";

static void handleRoot() {

  String page = FPSTR(PAGE_ROOT);
  page += otaUrl();
  page += FPSTR(PAGE_TAIL);

  server.sendHeader("Connection", "close");
  server.send(200, "text/html", page);
}

static void handleNotFound() {
  server.sendHeader("Connection", "close");
  server.send(404, "text/plain", "404\n");
}

// Called while the multipart body is being parsed, once per chunk.
static void handleUploadBody() {

  HTTPUpload& up = server.upload();

  if (up.status == UPLOAD_FILE_START) {

    writtenBytes = 0;
    totalBytes   = 0;
    errorText[0] = 0;

    // Content-Length carries the whole multipart envelope, a few hundred bytes
    // more than the image. Close enough for a progress bar, and the final
    // percentage is capped instead of being allowed to overshoot.
    if (server.hasHeader("Content-Length")) {
      totalBytes = (unsigned long)server.header("Content-Length").toInt();
    }

    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      snprintf(errorText, sizeof(errorText), "%s", Update.errorString());
      phase = OTA_FAILED;
    }

    else {
      phase = OTA_RECEIVING;
    }

    return;
  }

  if (phase == OTA_FAILED) {
    return;
  }

  if (up.status == UPLOAD_FILE_WRITE) {

    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      snprintf(errorText, sizeof(errorText), "%s", Update.errorString());
      phase = OTA_FAILED;
      return;
    }

    writtenBytes += up.currentSize;

    return;
  }

  if (up.status == UPLOAD_FILE_END) {

    if (!Update.end(true)) {
      snprintf(errorText, sizeof(errorText), "%s", Update.errorString());
      phase = OTA_FAILED;
      return;
    }

    phase     = OTA_DONE;
    restartAt = millis() + 1500;   // let the response reach the client first
  }
}

// Called once the whole request has been parsed.
static void handleFinished() {

  server.sendHeader("Connection", "close");

  if (writtenBytes == 0) {
    // A plain POST without the multipart field lands here.
    server.send(400, "text/plain",
                "NO IMAGE\nsend multipart field 'firmware'\n");
    return;
  }

  if (phase == OTA_DONE) {
    server.send(200, "text/plain", "OK\nrebooting\n");
    return;
  }

  server.send(500, "text/plain",
              String("FAILED\n") + (errorText[0] ? errorText : "unknown") + "\n");
}

void otaEnter() {

  if (!apRunning()) {
    apModeStart();
  }

  if (!apRunning()) {
    phase = OTA_FAILED;
    snprintf(errorText, sizeof(errorText), "AP START FAILED");
    return;
  }

  // Waiting for a laptop is not idling: the five minute shutdown would cut the
  // upload window short, so it is switched off for as long as this page is open.
  apSetKeepAlive(true);

  snprintf(ipBuf, sizeof(ipBuf), "%s", WiFi.softAPIP().toString().c_str());
  snprintf(urlBuf, sizeof(urlBuf), "http://%s:%u/update",
           ipBuf, (unsigned)OTA_PORT);

  if (!routesReady) {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/update", HTTP_POST, handleFinished, handleUploadBody);
    server.onNotFound(handleNotFound);
    routesReady = true;
  }

  if (!serverStarted) {
    server.begin();
    serverStarted = true;
  }

  phase        = OTA_WAITING;
  writtenBytes = 0;
  totalBytes   = 0;
  restartAt    = 0;
  errorText[0] = 0;

  Serial.print("[OTA] listening on ");
  Serial.println(urlBuf);
}

void otaLeave() {

  if (serverStarted) {
    server.stop();
    serverStarted = false;
  }

  apSetKeepAlive(false);
  apModeStop();

  phase = OTA_IDLE;
}

void otaPoll() {

  if (!serverStarted) {
    return;
  }

  server.handleClient();

  if (phase == OTA_WAITING && apClients() > 0) {
    phase = OTA_READY;
  }

  if (phase == OTA_DONE && restartAt != 0 &&
      (long)(millis() - restartAt) >= 0) {

    restartAt = 0;

    Serial.println("[OTA] rebooting into the new image");

    delay(50);
    ESP.restart();
  }
}

OtaPhase otaPhase() {
  return phase;
}

int otaPercent() {

  if (totalBytes == 0) {
    return 0;
  }

  // Content-Length covers the multipart envelope as well: boundary, part header
  // and the closing boundary add up to a few hundred bytes. Subtracting an
  // estimate keeps the bar honest instead of stopping at 99 %.
  unsigned long payload = totalBytes > OTA_ENVELOPE_BYTES
                        ? totalBytes - OTA_ENVELOPE_BYTES
                        : totalBytes;

  unsigned long pct = writtenBytes * 100UL / payload;

  if (pct > 100) {
    pct = 100;
  }

  return (int)pct;
}

unsigned long otaWritten() {
  return writtenBytes;
}

unsigned long otaTotal() {
  return totalBytes;
}

const char* otaErrorText() {
  return errorText;
}

const char* otaIp() {
  return ipBuf;
}

const char* otaUrl() {
  return urlBuf;
}