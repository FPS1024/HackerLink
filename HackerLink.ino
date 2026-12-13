// ==========================================
// HACKERLINK HL-32 V1  -  entry point
// Implementation lives in src/ (radio, ook, storage, ui, util);
// everything is pulled in through include/app.h
//
// Required libraries, install before building:
//   U8g2                          2.36.19+  (SSD1306 OLED)
//   SmartRC-CC1101-Driver-Lib     3.0.2+    (CC1101 radio)
//   ESP32 board support (core)    3.3.12
// Details and install notes: include/config.h, README.md
// ==========================================
#include "include/app.h"

void setup() {

  Serial.begin(115200);

  delay(200);

  Serial.println();
  Serial.println("=== HACKERLINK " HW_MODEL " / FW " FW_VERSION " ===");

  for (int i = 0; i < 4; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
  }

  pinMode(CC1101_GDO0, INPUT);

  display.begin();
  display.setContrast(200);

  drawSplash();

  hlLedInit();

  // Built-ins only at boot. The plugin loader mounts FATFS lazily, the first
  // time the Plugins menu is opened, so a plugin partition that is slow to
  // mount (or missing) cannot delay or crowd out Wi-Fi / Bluetooth startup.
  hlAppRegistryRebuild();

  Serial.printf("[boot] heap before radio: %u\n", (unsigned)ESP.getFreeHeap());

  loadCaptureLog();
  loadBand();          // must run before loadBursts(), legacy records take this band
  loadBursts();
  loadTxSettings();
  apModeLoad();        // access point credentials, generated on first boot
  sysInfoInit();       // flash geometry, cached: the image size is not cheap

  initRadio();

  // Prints the ABI table and the heap it has to live in. Cheap, and the first
  // thing worth seeing when an app refuses to mount.
  hlAppSelfTest();

  // Which presentation backend this build carries, and how many rows it fits.
  hlUiSelfTest();

  // The notice is part of the binary, and the boot log proves which wording this
  // build carries. Same hash as the About screen, checkable from the outside.
  hlLegalBoot();
}

void loop() {

  wifiScanPoll();
  apInfoPoll();
  cmPoll();
  waPoll();
#if HL_ENABLE_BT
  bleScanPoll();
  btClassicPoll();
#endif
  apModePoll();
  otaPoll();

  // Registry owned apps get one call per pass; it is budgeted and reported, not
  // armed against the watchdog, so a slow app cannot reset the whole device.
  hlAppLoop();

  pollButtons();

  // One LED per radio, following what the module flags say is actually in use.
  // Cheap: it only touches a pin when the mask changes.
  hlLedPoll();

  if (splashActive) {
    return;
  }

  if (radioMode == RMODE_PKT_RX) {
    pollPackets();
  }

  else if (radioMode == RMODE_OOK_RX) {
    scanRawBuffer();
    updateAutoScan();
    guardNoise();
  }

  if (
    radioOK &&
    radioMode == RMODE_PKT_RX &&
    millis() - lastSample >= SAMPLE_INTERVAL
  ) {

    lastSample = millis();

    updateRadio();
  }

  if (millis() - lastDraw >= DRAW_INTERVAL) {

    lastDraw = millis();

    switch (currentPage) {

      case MENU_PAGE:
        drawMenu();
        break;

      case OOK_RX_PAGE:
        drawOokRxPage();
        break;

      case OOK_LIST_PAGE:
        drawOokListPage();
        break;

      case TX_SET_PAGE:
        drawTxSettings();
        break;

      case LABEL_PAGE:
        drawLabelPage();
        break;

      case FRAME_DELETE_PAGE:
        drawFrameDeletePage();
        break;

      case LISTENING_PAGE:
        drawListeningPage();
        break;

      case CAPTURE_LOG_PAGE:
        drawCaptureLog();
        break;

      case DELETE_CONFIRM_PAGE:
        drawDeleteConfirm();
        break;

      case TRANSMIT_PAGE:
        drawTransmitPage();
        break;


      case ABOUT_PAGE:
        drawAbout();
        break;



      case DEVICE_MANAGER_PAGE:
        drawDeviceManagerPage();
        break;

      case PLACEHOLDER_PAGE:
        drawPlaceholderPage();
        break;








#if HL_ENABLE_BT





#endif

      case OTA_PAGE:
        drawOtaPage();
        break;

      case APP_PAGE:
        // Whatever the registry has mounted owns the frame. Nothing mounted means
        // the page was left over from a refused mount, so fall back to the menu.
        if (hlAppActive()) {
          hlAppDraw();
        }

        else {
          drawMenu();
        }

        break;

      case PAGE_NONE:
        // Entries that only open a submenu never become the current page
        break;
    }
  }
}
