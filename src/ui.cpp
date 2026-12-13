#include "../include/app.h"

// ==========================================
// UI: OLED drawing, button scanning, page navigation
// ==========================================

// menus show 3 rows at a time and keep the selected row inside the window
static const int MENU_VISIBLE = 3;
static const int MENU_ROW_H   = 14;

void drawHexByte(int x, int y, uint8_t value) {

  const char* digits = "0123456789ABCDEF";

  char text[3];

  text[0] = digits[(value >> 4) & 0x0F];
  text[1] = digits[value & 0x0F];
  text[2] = '\0';

  display.drawStr(x, y, text);
}

void drawSplash() {

  display.clearBuffer();

  display.setFont(u8g2_font_helvB14_tf);

  const char* title = "HackerLink";

  display.drawStr(
    (128 - display.getStrWidth(title)) / 2,
    29,
    title
  );

  display.setFont(u8g2_font_6x10_tf);

  const char* subtitle = "Connect to the world!";

  display.drawStr(
    (128 - display.getStrWidth(subtitle)) / 2,
    47,
    subtitle
  );

  display.setFont(u8g2_font_5x7_tf);

  const char* ver = "V" FW_VERSION;

  display.drawStr(
    (128 - display.getStrWidth(ver)) / 2,
    61,
    ver
  );

  display.sendBuffer();
}

void gotoPage(Page page) {

  currentPage = page;

  qrDrawn = false;   // any page change invalidates the cached QR bitmap

  // The ESP32 runs one radio at a time: as soon as we are not on a Wi-Fi screen
  // the Wi-Fi front end (and the beacon sniffer) is shut down again, otherwise
  // its coexistence timers disturb sub-GHz capture. Access point mode keeps the
  // radio alive across its two pages - the join QR has to work while someone is
  // actually standing there with a phone - but not beyond them.
  // Every front end is stopped first, always. The old dispatch had to be careful
  // here: it kept the current page's own scanner alive and switched only what
  // changed. Apps do not need that care - gotoPage(APP_PAGE) runs before
  // hlAppMount(), which then reserves exactly what the app asked for. So this is
  // now a plain "all off", and the only page that still owns a radio through
  // this function is OTA, which starts its own access point for the upload.
  if (page != OTA_PAGE) {

    // Stops the upload server before the interface it is bound to disappears.
    otaLeave();
    apModeStop();
  }

  wifiScanLeave();
  apInfoStop();
  cmLeave();
  waLeave();

#if HL_ENABLE_BT
  bleScanLeave();     // the tables survive, only the scan stops
  btClassicLeave();
#endif

  switch (page) {

    case OOK_RX_PAGE:
      radioEnterOokRx();
      break;

    case OOK_LIST_PAGE:
    case TX_SET_PAGE:
    case LABEL_PAGE:
    case FRAME_DELETE_PAGE:
      radioIdle();
      break;

    case LISTENING_PAGE:
    case TRANSMIT_PAGE:
      radioEnterPacketRx();
      break;








#if HL_ENABLE_BT
    // The four BLE screens share one scan: entering any of them starts it and
    // the table is already populated when the next one opens.

#endif

    case OTA_PAGE:
      radioIdle();       // one radio at a time
      apInfoStop();
      wifiScanLeave();
      otaEnter();
      break;

    case MENU_PAGE:
      // Leaving a live screen always restores the default: store what you hear
      captureEnabled = true;
      radioIdle();
      break;

    default:
      break;
  }
}

void handleButton(int key) {

  // MENUS (every level)
  if (currentPage == MENU_PAGE) {

    if (key == 0) {
      menuMove(-1);
    }

    else if (key == 1) {
      menuMove(1);
    }

    else if (key == 2) {
      MenuId parent = menuParent(currentMenu);

      if (parent != MENU_COUNT) {
        menuOpen(parent);
      }
    }

    else if (key == 3) {
      menuActivate();
    }

    return;
  }

  // OOK SNIFFER
  // Pages owned by the app registry. The mounted app gets first refusal on every
  // key; BACK is the one it cannot keep, so leave() always runs exactly once.
  if (currentPage == APP_PAGE) {

    if (hlAppDispatchKey((uint8_t)key)) {
      return;
    }

    if (key == 2) {

      hlAppUnmount();

      gotoPage(MENU_PAGE);
    }

    return;
  }

  if (currentPage == OOK_RX_PAGE) {

    if (key == 2) {
      radioIdle();
      gotoPage(MENU_PAGE);
    }

    else if (key == 3) {

      frameCount = 0;
      selectedFrame = 0;
      totalRawFrames = 0;

      saveBursts();

      Serial.println("[OOK] frames cleared");
    }

    return;
  }

  // FRAME LIST
  if (currentPage == OOK_LIST_PAGE) {

    if (frameCount > 0) {

      if (key == 0) {

        selectedFrame--;

        if (selectedFrame < 0) {
          selectedFrame = frameCount - 1;
        }
      }

      else if (key == 1) {

        selectedFrame++;

        if (selectedFrame >= frameCount) {
          selectedFrame = 0;
        }
      }
    }

    if (key == 3) {
      replayFrame(selectedFrame);
    }

    else if (key == 2) {
      gotoPage(MENU_PAGE);
    }

    return;
  }

  // FRAME DELETE
  if (currentPage == FRAME_DELETE_PAGE) {

    if (key == 3) {

      deleteFrame(selectedFrame);

      gotoPage(OOK_LIST_PAGE);
    }

    else if (key == 2) {

      gotoPage(OOK_LIST_PAGE);
    }

    return;
  }

  // LABEL
  if (currentPage == LABEL_PAGE) {

    if (key == 3 && selectedFrame >= 0 && selectedFrame < frameCount) {

      uint8_t v = frames[selectedFrame].label + 1;

      if (v >= LABEL_COUNT) {
        v = 0;
      }

      frames[selectedFrame].label = v;
    }

    else if (key == 2) {

      saveBursts();
      gotoPage(OOK_LIST_PAGE);
    }

    return;
  }

  // TX SETTINGS
  if (currentPage == TX_SET_PAGE) {

    if (key == 0) {

      txSetIndex--;

      if (txSetIndex < 0) {
        txSetIndex = 3;
      }
    }

    else if (key == 1) {

      txSetIndex++;

      if (txSetIndex > 3) {
        txSetIndex = 0;
      }
    }

    else if (key == 2) {

      saveTxSettings();
      gotoPage(MENU_PAGE);
    }

    else if (key == 3) {

      if (txSetIndex == 0) {

        replayTimes++;

        if (replayTimes > 10) {
          replayTimes = 1;
        }

      } else if (txSetIndex == 1) {

        replayGapMs += 5;

        if (replayGapMs > 60) {
          replayGapMs = 5;
        }

      } else if (txSetIndex == 2) {

        bandIndex++;

        if (bandIndex >= BAND_COUNT) {
          bandIndex = 0;
        }

        applyBand();
      }

      else {

        autoScan = !autoScan;
      }

      saveTxSettings();
    }

    return;
  }

  // LISTENING PAGE
  if (currentPage == LISTENING_PAGE) {

    if (key == 2) {
      gotoPage(MENU_PAGE);
    }

    else if (key == 3) {
      selectedCapture = 0;
      gotoPage(CAPTURE_LOG_PAGE);
    }

    return;
  }

  // CAPTURE LOG
  if (currentPage == CAPTURE_LOG_PAGE) {

    if (key == 0 && captureCount > 0) {

      selectedCapture--;

      if (selectedCapture < 0) {
        selectedCapture = captureCount - 1;
      }
    }

    else if (key == 1 && captureCount > 0) {

      selectedCapture++;

      if (selectedCapture >= captureCount) {
        selectedCapture = 0;
      }
    }

    else if (key == 2) {
      gotoPage(LISTENING_PAGE);
    }

    return;
  }

  // DELETE CONFIRMATION
  if (currentPage == DELETE_CONFIRM_PAGE) {

    if (key == 2) {
      currentPage = CAPTURE_LOG_PAGE;
    }

    else if (key == 3) {
      deleteSelectedCapture();
    }

    return;
  }

  // TRANSMIT
  if (currentPage == TRANSMIT_PAGE) {

    if (key == 2) {
      gotoPage(MENU_PAGE);
    }

    else if (key == 3) {
      transmitTestPacket();
    }

    return;
  }

  // ABOUT
  // OK is deliberately unused: the repository QR used to live here, but
  // redrawing a full white sheet made leaving the page stall for a moment, and
  // the symbol nobody actually scans was not worth that. Long press OK opens
  // the OTA page instead, which is something the hands can use.
  if (currentPage == ABOUT_PAGE) {

    if (key == 3) {

      aboutView = (aboutView + 1) % 2;
      aboutTop = 0;
    }

    else if (aboutView == 1 && key == 0) {

      aboutTop = (aboutTop >= 4) ? aboutTop - 4 : 0;
    }

    else if (aboutView == 1 && key == 1) {

      int last = hlLegalLines() - NOTICE_ROWS;

      if (aboutTop < last) {
        aboutTop += 4;
      }

      if (aboutTop > last) {
        aboutTop = (last > 0) ? last : 0;
      }
    }

    else if (key == 2) {
      menuOpen(MENU_MAIN);
    }

    return;
  }

  // OTA UPDATE
  if (currentPage == OTA_PAGE) {

    if (key == 2) {
      gotoPage(ABOUT_PAGE);
    }

    return;
  }

  // WIFI LIST

  // WIFI DETAIL

  // BEACON VIEW

  // ACCESS POINT MODE
  // OK is the switch itself; UP shows the join QR while the network is up.
  // A new password is a long press, so it cannot happen by accident: every
  // client already joined would be kicked off.

  // ACCESS POINT JOIN QR

  // CHANNEL MONITOR
  // OK freezes the picture: the sweep needs 3.2 s per pass, which is a long
  // time to chase a number that keeps being overwritten.

  // WI-FI ANALYZER
  // OK clears the waterfall instead of pausing it: the history is the point,
  // and after moving the board the old streaks are just stale.

#if HL_ENABLE_BT
  // BLE LIST

  // BLE DEVICE DETAIL
  // Two pages: identity and radio, then whatever payload the device carried.
  // OK hands the device to the signal page, which is the only thing that wants
  // to keep following one address after the list has moved on.

  // DEVICE EXPLORER

  // BEACON LAB

  // BLE SIGNAL

  // CLASSIC INQUIRY
#endif

  // OTHER PAGES
  if (key == 2) {
    gotoPage(MENU_PAGE);
  }
}

void pollButtons() {

  for (int i = 0; i < 4; i++) {

    bool reading = digitalRead(buttonPins[i]);

    if (reading != lastButtonReading[i]) {
      lastDebounce[i] = millis();
    }

    if (millis() - lastDebounce[i] > DEBOUNCE_MS) {

      if (reading != buttonState[i]) {

        buttonState[i] = reading;

        if (buttonState[i] == LOW) {

          if (splashActive) {

            splashActive = false;
            currentMenu = MENU_MAIN;
            currentPage = MENU_PAGE;
          }

          else if (i == 3 && (currentPage == CAPTURE_LOG_PAGE ||
                              currentPage == OOK_LIST_PAGE ||
                              currentPage == ABOUT_PAGE ||
                              (currentPage == APP_PAGE && hlAppIs("wifi.ap")))) {

            okPressStarted = millis();
            okLongPressHandled = false;
          }

          else if (i == 2 && currentPage == OOK_LIST_PAGE && frameCount > 0) {

            backPressStarted = millis();
            backLongPressHandled = false;
          }

          else {

            handleButton(i);
          }
        }

        else if (i == 3) {

          if (okPressStarted > 0 && !okLongPressHandled) {

            if (currentPage == OOK_LIST_PAGE && frameCount > 0) {
              handleButton(3);          // short press = replay
            }

            else if (currentPage == APP_PAGE && hlAppIs("wifi.ap")) {
              handleButton(3);          // short press = switch the access point
            }
          }

          okPressStarted = 0;
        }

        else if (i == 2) {

          if (backPressStarted > 0 && !backLongPressHandled) {
            handleButton(2);
          }

          backPressStarted = 0;
        }
      }
    }

    lastButtonReading[i] = reading;
  }

  if (
    !splashActive &&
    currentPage == CAPTURE_LOG_PAGE &&
    buttonState[3] == LOW &&
    okPressStarted > 0 &&
    !okLongPressHandled &&
    millis() - okPressStarted >= LONG_PRESS_MS
  ) {

    okLongPressHandled = true;

    if (captureCount > 0) {
      currentPage = DELETE_CONFIRM_PAGE;
    }
  }

  // long press OK on the list page = delete this record
  if (
    !splashActive &&
    currentPage == OOK_LIST_PAGE &&
    buttonState[3] == LOW &&
    okPressStarted > 0 &&
    !okLongPressHandled &&
    millis() - okPressStarted >= LONG_PRESS_MS
  ) {

    okLongPressHandled = true;

    if (frameCount > 0) {
      gotoPage(FRAME_DELETE_PAGE);
    }
  }

  // long press BACK on the list page = rename this record
  if (
    !splashActive &&
    currentPage == OOK_LIST_PAGE &&
    buttonState[2] == LOW &&
    backPressStarted > 0 &&
    !backLongPressHandled &&
    millis() - backPressStarted >= LONG_PRESS_MS
  ) {

    backLongPressHandled = true;

    gotoPage(LABEL_PAGE);
  }

  // long press OK on the About page = firmware update over the access point
  if (
    !splashActive &&
    currentPage == ABOUT_PAGE &&
    buttonState[3] == LOW &&
    okPressStarted > 0 &&
    !okLongPressHandled &&
    millis() - okPressStarted >= LONG_PRESS_MS
  ) {

    okLongPressHandled = true;

    gotoPage(OTA_PAGE);
  }

  // long press OK on the access point page = new password
  if (
    !splashActive &&
    currentPage == APP_PAGE &&
    hlAppIs("wifi.ap") &&
    buttonState[3] == LOW &&
    okPressStarted > 0 &&
    !okLongPressHandled &&
    millis() - okPressStarted >= LONG_PRESS_MS
  ) {

    okLongPressHandled = true;

    apModeRegenerate();
  }
}

// Keep the selection inside the window, then hand the scene to the backend.
// The row count comes from the backend, not from a constant here: a taller
// panel simply scrolls later, and no kernel code changes.
void drawScrollingMenu(
  const char* title,
  const char* badge,
  const MenuEntry* entries,
  int count,
  int selected,
  int& top
) {

  if (count <= 0) {
    return;
  }

  int rows = (int)hlUiRowsPerScreen();

  if (rows < 1) {
    rows = 1;
  }

  if (top > selected) {
    top = selected;
  }

  if (top < selected - (rows - 1)) {
    top = selected - (rows - 1);
  }

  if (top > count - rows) {
    top = count - rows;
  }

  if (top < 0) {
    top = 0;
  }

  // Labels are borrowed, not copied: the tables live in flash for the whole
  // run. The window is capped because a scene is built on the stack.
  static const char* labels[24];

  int n = (count > 24) ? 24 : count;

  for (int i = 0; i < n; i++) {
    labels[i] = entries[i].label;
  }

  hl_scene_t scene = {};

  scene.head.kind  = HL_SC_MENU;
  scene.head.title = title;
  scene.head.badge = badge;

  scene.u.menu.items    = labels;
  scene.u.menu.count    = (uint16_t)n;
  scene.u.menu.selected = (uint16_t)((selected < n) ? selected : n - 1);
  scene.u.menu.top      = (uint16_t)top;

  hlUiDraw(&scene);
}

void drawMenu() {

  int count = 0;

  const MenuEntry* entries = menuTable(currentMenu, count);

  if (entries == nullptr || count <= 0) {
    return;
  }

  drawScrollingMenu(
    menuTitle(currentMenu),
    (currentMenu == MENU_MAIN) ? "HL-32" : nullptr,
    entries,
    count,
    menuIndex,
    menuTop
  );
}

void drawOokRxPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "OOK SNIFFER");

  const char* stateTag = "STOP";

  if (rawArmed) {

    if (millis() - lastNoiseMs < 2000) {
      stateTag = "NOIS";
    } else if (!autoScan) {
      stateTag = "ARMED";
    } else if (millis() < bandLockUntil) {
      stateTag = "HOLD";
    } else {
      stateTag = "SCAN";
    }
  }

  display.drawStr(92, 9, stateTag);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  // RSSI is the key to telling a real signal from noise on 315:
  // if it stays above -50 dBm with no button pressed, another carrier owns the band
  if (radioOK) {
    lastRssi = ELECHOUSE_cc1101.getRssi();
  }

  display.setCursor(3, 23);
  display.print("EDGES ");
  display.print(ringEdges);

  display.setCursor(66, 23);
  display.print("RSSI ");
  display.print(lastRssi);

  display.setCursor(3, 33);
  display.print("FRM ");
  display.print(frameCount);
  display.print("/");
  display.print(MAX_FRAMES);

  display.setCursor(52, 33);
  display.print("ARM ");
  display.print(armCount);

  display.setCursor(3, 43);
  display.print("LAST ");

  if (frameCount > 0) {

    const RawFrame& f = frames[selectedFrame];

    display.print(f.count);
    display.print("e x");
    display.print(f.repeats);

    display.setCursor(86, 43);
    display.print("ID ");
    display.print(selectedFrame + 1);
  } else {
    display.print("--");
  }

  display.setCursor(3, 53);
  display.print("CODE ");

  if (frameCount > 0) {

    uint32_t code;
    int bits;

    if (decodeFrameGuess(frames[selectedFrame], code, bits)) {

      drawHexByte(34, 53, (uint8_t)(code >> 16));
      drawHexByte(44, 53, (uint8_t)(code >> 8));
      drawHexByte(54, 53, (uint8_t)code);

      display.setCursor(66, 53);
      display.print(bits);
      display.print("b");
    } else {
      display.print("n/a");
    }
  } else {
    display.print("--");
  }

  display.drawStr(3, 63, bandNames[bandIndex]);
  display.drawStr(40, 63, "OK:CLR");
  display.drawStr(96, 63, captureEnabled ? "REC" : "MON");

  display.sendBuffer();
}

void drawTxSettings() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 10, "TX SETTINGS");

  display.drawHLine(0, 13, 128);

  display.setFont(u8g2_font_5x7_tf);

  for (int i = 0; i < 4; i++) {

    int y = 21 + i * 10;

    if (i == txSetIndex) {

      display.drawBox(1, y - 7, 126, 10);

      display.setDrawColor(0);
    }

    display.setCursor(6, y);

    if (i == 0) {
      display.print("REPEAT");
    } else if (i == 1) {
      display.print("GAP");
    } else if (i == 2) {
      display.print("BAND MHz");
    } else {
      display.print("AUTO SCAN");
    }

    display.setCursor(64, y);

    if (i == 0) {
      display.print(replayTimes);
      display.print(" x");
    } else if (i == 1) {
      display.print(replayGapMs);
      display.print(" ms");
    } else if (i == 2) {
      display.print(bandNames[bandIndex]);
    } else {
      display.print(autoScan ? "ON" : "OFF");
    }

    display.setDrawColor(1);
  }

  display.drawStr(3, 63, "OK:CHG  BACK:SAVE");

  display.sendBuffer();
}

void drawLabelPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 10, "SET LABEL");

  display.setCursor(96, 10);
  display.print("#");
  display.print(selectedFrame + 1);

  display.drawHLine(0, 13, 128);

  if (selectedFrame >= 0 && selectedFrame < frameCount) {

    display.setFont(u8g2_font_helvB12_tf);

    const char* name = labelNames[frames[selectedFrame].label];

    display.drawStr(
      (128 - display.getStrWidth(name)) / 2,
      40,
      name
    );
  }

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 54, "OK:NEXT");
  display.drawStr(3, 62, "BACK:SAVE");

  display.sendBuffer();
}

void drawFrameDeletePage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 10, "DELETE FRAME?");

  display.drawHLine(0, 13, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (selectedFrame >= 0 && selectedFrame < frameCount) {

    const RawFrame& f = frames[selectedFrame];

    display.setCursor(3, 26);
    display.print("#");
    display.print(selectedFrame + 1);
    display.print("  ");

    if (f.label > 0) {
      display.print(labelNames[f.label]);
    } else {
      uint32_t code;
      int bits;

      if (decodeFrameGuess(f, code, bits)) {
        display.print("code ");
        display.print(code, HEX);
      } else {
        display.print("RAW");
      }
    }

    display.setCursor(3, 37);
    display.print(bandNames[f.band]);
    display.print("MHz  ");
    display.print(f.count);
    display.print("e  x");
    display.print(f.repeats);

    display.drawStr(3, 50, "THIS CANNOT BE UNDONE");
  }

  display.drawStr(3, 61, "OK:DEL   BACK:NO");

  display.sendBuffer();
}

void drawOokListPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "SAVED FRAMES");

  display.setCursor(94, 9);
  display.print(frameCount);
  display.print("/");
  display.print(MAX_FRAMES);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (frameCount == 0) {

    display.drawStr(3, 30, "NO FRAMES RECORDED");
    display.drawStr(3, 42, "USE OOK SNIFFER");
    display.drawStr(3, 60, "BACK: RETURN");

  } else {

    for (int row = 0; row < 5; row++) {

      int index = row;

      if (frameCount > 5) {

        int first = selectedFrame - 2;

        if (first < 0) first = 0;
        if (first > frameCount - 5) first = frameCount - 5;

        index = first + row;
      }

      if (index >= frameCount) {
        break;
      }

      int y = 21 + row * 10;

      if (index == selectedFrame) {

        display.drawBox(1, y - 7, 126, 10);

        display.setDrawColor(0);
      }

      display.setCursor(4, y);
      display.print(index + 1);

      if (frames[index].label > 0) {

        display.drawStr(13, y, labelNames[frames[index].label]);

      } else {

        uint32_t code;
        int bits;

        if (decodeFrameGuess(frames[index], code, bits)) {

          drawHexByte(13, y, (uint8_t)(code >> 16));
          drawHexByte(23, y, (uint8_t)(code >> 8));
          drawHexByte(33, y, (uint8_t)code);

        } else {

          display.drawStr(13, y, "RAW");
        }
      }

      display.setCursor(62, y);
      display.print(frames[index].count);
      display.print("e");

      display.setCursor(96, y);
      display.print("x");
      display.print(frames[index].repeats);

      display.setDrawColor(1);
    }

  }

  display.sendBuffer();
}

void drawListeningPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "HACKERLINK");

  display.drawStr(
    94, 9,
    (radioOK && currentMARC == 0x0D) ? "RX" : "WAIT"
  );

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_helvB12_tf);

  display.drawStr(3, 26, "LISTENING...");

  display.setFont(u8g2_font_5x7_tf);

  display.setCursor(3, 36);
  display.print(bandFreq(), 2);
  display.print("MHz FSK");

  display.setCursor(3, 45);
  display.print("RSSI: ");
  display.print(currentRSSI);
  display.print(" dBm");

  display.setCursor(3, 54);
  display.print("PKT: ");
  display.print(packetsReceived);

  display.setCursor(64, 54);
  display.print("SAVED: ");
  display.print(captureCount);

  display.setCursor(3, 63);
  display.print("LAST: ");

  if (lastPacketLength > 0) {

    for (int i = 0; i < 3; i++) {
      drawHexByte(26 + i * 10, 63, lastPacketData[i]);
    }

    display.setCursor(58, 63);
    display.print(lastPacketLength);
    display.print("B ");
    display.print(lastPacketRSSI);

  } else {

    display.print("NO PACKET YET");
  }

  display.sendBuffer();
}

void drawCaptureLog() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "SAVED SIGNALS");

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (captureCount == 0) {

    display.drawStr(3, 32, "NO SAVED RECORDS");

    display.drawStr(3, 59, "BACK TO LISTENING");

  }

  else {

    int first = selectedCapture - 1;

    if (first < 0) {
      first = 0;
    }

    if (first > captureCount - 4) {
      first = max(0, captureCount - 4);
    }

    for (int row = 0; row < 4; row++) {

      int index = first + row;

      if (index >= captureCount) {
        break;
      }

      CaptureEvent event = captureLog[index];

      int y = 21 + row * 10;

      if (index == selectedCapture) {

        display.drawBox(1, y - 7, 126, 9);

        display.setDrawColor(0);
      }

      display.setCursor(3, y);

      display.print("#");
      display.print(event.sequence);

      display.setCursor(34, y);

      display.print(
        event.type == EVENT_PACKET ? "PKT" : "ENR"
      );

      display.setCursor(56, y);

      display.print(event.rssi);

      if (event.type == EVENT_PACKET) {

        int bytes = event.length > 3 ? 3 : event.length;

        for (int i = 0; i < bytes; i++) {
          drawHexByte(84 + i * 10, y, event.data[i]);
        }
      }

      display.setDrawColor(1);
    }
  }

  display.sendBuffer();
}

void drawDeleteConfirm() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 10, "DELETE RECORD?");

  display.drawHLine(0, 13, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (captureCount > 0) {

    display.setCursor(3, 26);

    display.print("SIGNAL #");
    display.print(captureLog[selectedCapture].sequence);

    display.setCursor(3, 37);

    display.print(
      captureLog[selectedCapture].type == EVENT_PACKET
        ? "PKT "
        : "ENR "
    );

    display.print("RSSI: ");
    display.print(captureLog[selectedCapture].rssi);

    if (captureLog[selectedCapture].type == EVENT_PACKET) {

      int bytes = captureLog[selectedCapture].length;

      if (bytes > PAYLOAD_KEEP) {
        bytes = PAYLOAD_KEEP;
      }

      for (int i = 0; i < bytes; i++) {
        drawHexByte(3 + i * 10, 48, captureLog[selectedCapture].data[i]);
      }
    }
  }

  display.drawStr(3, 58, "OK:CONFIRM  BACK:CANCEL");

  display.sendBuffer();
}

void drawTransmitPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "PACKET TX");

  display.drawStr(
    102, 9,
    radioOK ? "TX" : "ERR"
  );

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.setCursor(3, 24);
  display.print(bandFreq(), 2);
  display.print("MHz 2-FSK ");
  display.print(RADIO_TX_POWER);
  display.print("dBm");

  display.setCursor(3, 34);
  display.print("SYNC D391  CRC ON  ");
  display.print(RADIO_DRATE, 1);
  display.print("k");

  display.drawStr(3, 44, "OK: SEND TEST PACKET");

  display.setCursor(3, 53);
  display.print("TX COUNT: ");
  display.print(txCount);

  display.setCursor(3, 63);
  display.print("LAST: ");

  if (lastTxLength > 0) {

    for (int i = 0; i < 3; i++) {
      drawHexByte(26 + i * 10, 63, lastTxBytes[i]);
    }

    display.setCursor(58, 63);
    display.print(lastTxLength);
    display.print("B");

  } else {

    display.print("--");
  }

  display.sendBuffer();
}

const char* modeText() {

  switch (radioMode) {

    case RMODE_PKT_RX: return "PKT RX";
    case RMODE_OOK_RX: return "OOK RX";
    case RMODE_OOK_TX: return "OOK TX";
    default: return "IDLE";
  }
}

// Shared by the storage page: one outlined bar, filled from the left
static void drawProgressBar(int x, int y, int w, int h, int pct) {

  if (pct < 0) {
    pct = 0;
  }

  if (pct > 100) {
    pct = 100;
  }

  display.drawFrame(x, y, w, h);

  int inner = w - 2;

  int fill = (inner * pct + 50) / 100;

  if (fill > 0) {
    display.drawBox(x + 1, y + 1, fill, h - 2);
  }
}

// System Info is a small booklet: one topic per page, UP / DOWN to turn pages.
// Every page keeps the same frame (title, page counter, rule), so flipping does
// not feel like jumping between unrelated screens. Body text stays 5x7 and each
// line is kept under 20 characters, which is what fits next to the 3 px margin.
void drawSystemInfo() {

  char buf[32];

  if (sysInfoPage >= SYSINFO_PAGES) {
    sysInfoPage = 0;
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(2, 10, "SYSTEM INFO");

  snprintf(buf, sizeof(buf), "%d/%d", sysInfoPage + 1, SYSINFO_PAGES);

  display.drawStr(128 - display.getStrWidth(buf) - 3, 10, buf);

  display.drawHLine(0, 13, 128);

  display.setFont(u8g2_font_5x7_tf);

  switch (sysInfoPage) {

    // ---------------- page 1: hardware ----------------
    case 0:

      display.drawStr(3, 23, "BOARD  " HW_MODEL);

      snprintf(buf, sizeof(buf), "CHIP   %s", ESP.getChipModel());
      display.drawStr(3, 33, buf);

      snprintf(buf, sizeof(buf), "CORES  %d @ %lu MHz", ESP.getChipCores(),
               (unsigned long)getCpuFrequencyMhz());
      display.drawStr(3, 43, buf);

      // Chip size is what the chip really has; MAP is how much of it this
      // firmware's partition table reaches. When they differ the rest is simply
      // unused, which is the usual reason a 16 MB board reports 4 MB numbers.
      {
        unsigned long chipMB = sysChipBytes() / (1024UL * 1024UL);
        unsigned long mapMB  = sysMapBytes()  / (1024UL * 1024UL);

        if (mapMB == 0 || mapMB >= chipMB) {
          snprintf(buf, sizeof(buf), "FLASH %luMB  PSRAM %s", chipMB,
                   (ESP.getPsramSize() > 0) ? "yes" : "no");
        }

        else {
          snprintf(buf, sizeof(buf), "FLASH %luM MAP %luM PSRAM %s", chipMB,
                   mapMB, (ESP.getPsramSize() > 0) ? "y" : "n");
        }
      }
      display.drawStr(3, 53, buf);

      {
        uint64_t mac = ESP.getEfuseMac();

        snprintf(buf, sizeof(buf), "MAC %04lX%08lX",
                 (unsigned long)((uint16_t)(mac >> 32)),
                 (unsigned long)(uint32_t)mac);
      }
      display.drawStr(3, 63, buf);

      break;

    // ---------------- page 2: flash and RAM ----------------
    case 1:
    {
      // Everything here was cached by sysInfoInit(): ESP.getSketchSize() walks
      // the whole image with a verify, and doing that from this 150 ms draw loop
      // is what used to lock the board up on this page.
      //
      // The bar is image against one app slot, which is the number that decides
      // whether an OTA image fits. "Free sketch space" is deliberately not shown
      // any more: that call returns the size of the *other* slot, not free space.
      uint32_t image = sysImageBytes();
      uint32_t slot  = sysSlotBytes();

      int pct = 0;

      if (slot > 0 && image > 0) {
        pct = (int)((uint64_t)image * 100 / slot);

        if (pct > 100) {
          pct = 100;
        }
      }

      display.drawStr(3, 22, "APP FLASH");

      snprintf(buf, sizeof(buf), "%d%%", pct);

      display.drawStr(128 - display.getStrWidth(buf) - 3, 22, buf);

      drawProgressBar(3, 25, 122, 10, pct);

      snprintf(buf, sizeof(buf), "IMAGE %lu KB", (unsigned long)(image / 1024));
      display.drawStr(3, 45, buf);

      snprintf(buf, sizeof(buf), "SLOT  %lu KB %s", (unsigned long)(slot / 1024),
               sysSlotLabel());
      display.drawStr(3, 54, buf);

      snprintf(buf, sizeof(buf), "HEAP  %lu / %lu KB",
               (unsigned long)(ESP.getFreeHeap() / 1024),
               (unsigned long)(ESP.getHeapSize() / 1024));
      display.drawStr(3, 63, buf);

      break;
    }

    // ---------------- page 3: radio ----------------
    case 2:

      display.drawStr(3, 23, radioOK ? "CC1101  OK" : "CC1101  ERROR");

      display.drawStr(128 - display.getStrWidth(modeText()) - 3, 23,
                      modeText());

      snprintf(buf, sizeof(buf), "BAND   %.2f MHz", bandFreq());
      display.drawStr(3, 33, buf);

      snprintf(buf, sizeof(buf), "AUTOSCAN  %s", autoScan ? "ON" : "OFF");
      display.drawStr(3, 43, buf);

      snprintf(buf, sizeof(buf), "REC %d/%d    PKT %lu", frameCount, MAX_FRAMES,
               (unsigned long)packetsReceived);
      display.drawStr(3, 53, buf);

      snprintf(buf, sizeof(buf), "RSSI %d  EDGES %lu", lastRssi,
               (unsigned long)ringEdges);
      display.drawStr(3, 63, buf);

      break;

    // ---------------- page 4: firmware ----------------
    default:

      display.drawStr(3, 23, "FIRMWARE  V" FW_VERSION);

      snprintf(buf, sizeof(buf), "CORE      %d.%d.%d", ESP_ARDUINO_VERSION_MAJOR,
               ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
      display.drawStr(3, 33, buf);

      snprintf(buf, sizeof(buf), "IDF       %s", ESP.getSdkVersion());
      display.drawStr(3, 43, buf);

      display.drawStr(3, 53, "BUILT  " __DATE__);

      display.drawStr(3, 63, "FPS1024/HackerLink");

      break;
  }

  display.sendBuffer();
}

void drawAbout() {

  display.clearBuffer();

  // Defensive: the QR page draws with colour 0 and restores 1, but text here
  // must never be rendered in black.
  display.setDrawColor(1);

  display.setFont(u8g2_font_6x10_tf);

  if (aboutView == 0) {

    display.drawStr(2, 10, "ABOUT HACKERLINK");

    display.drawHLine(0, 13, 128);

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 22, "MODEL   " HW_MODEL);
    display.drawStr(3, 33, "FIRMWARE V" FW_VERSION);
    display.drawStr(3, 44, "BUILD   " __DATE__);
    display.drawStr(3, 55, REPO_SLUG);
    display.drawStr(3, 63, "OK = NOTICE");

    display.sendBuffer();

    return;
  }

  // Notice of use. The text is read straight out of flash, one line at a time,
  // and scrolled rather than shrunk: this is the one screen that has to stay
  // legible on a 0.96 inch panel.
  char buf[16];

  display.drawStr(2, 10, "NOTICE OF USE");

  int lines = hlLegalLines();

  int last = (lines > NOTICE_ROWS) ? lines - NOTICE_ROWS : 0;

  if (aboutTop > last) {
    aboutTop = last;
  }

  snprintf(buf, sizeof(buf), "%d/%d", aboutTop / NOTICE_STEP + 1,
           last / NOTICE_STEP + 1);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(125 - display.getStrWidth(buf), 10, buf);

  display.drawHLine(0, 13, 128);

  for (int row = 0; row < NOTICE_ROWS; row++) {

    const char* text = hlLegalLine(aboutTop + row);

    if (text == nullptr) {
      break;
    }

    display.drawStr(3, 23 + row * 10, text);
  }

  if (aboutTop > 0) {
    display.drawStr(118, 21, "^");
  }

  if (aboutTop + NOTICE_ROWS < lines) {
    display.drawStr(118, 63, "v");
  }

  display.sendBuffer();
}

void drawMonitorPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "SIGNAL MONITOR");

  display.drawStr(100, 9, captureEnabled ? "REC" : "MON");

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (radioOK) {
    lastRssi = ELECHOUSE_cc1101.getRssi();
  }

  display.setCursor(3, 23);
  display.print("MODE ");
  display.print(modeText());

  display.setCursor(70, 23);
  display.print(bandNames[bandIndex]);

  display.setCursor(3, 33);
  display.print("RSSI ");
  display.print(lastRssi);
  display.print(" dBm");

  display.setCursor(3, 43);
  display.print("EDGES ");
  display.print(ringEdges);

  display.setCursor(3, 53);
  display.print("SIGNALS ");
  display.print(frameCount);
  display.print("  PKT ");
  display.print(packetsReceived);

  display.drawStr(3, 63, "BACK TO EXIT");

  display.sendBuffer();
}


void drawDeviceManagerPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "DEVICE MANAGER");

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  // One list per radio. Only the sub-GHz counters exist so far; the other
  // modules stay at zero until their scanners are implemented.
  display.setCursor(3, 23);
  display.print("SUB-GHZ  ");
  display.print(frameCount);
  display.print(" saved");

  display.setCursor(3, 33);
  display.print("PACKETS  ");
  display.print(captureCount);
  display.print(" logged");

  display.setCursor(3, 43);
  display.print("BT DEV   0");

  display.setCursor(3, 53);
  display.print("WIFI DEV 0");

  display.drawStr(3, 63, "OPEN WIRELESS");

  display.sendBuffer();
}


void drawPlaceholderPage() {

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, placeholderLabel);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 26, "MODULE EMPTY");

  display.drawStr(3, 38, "NOT WIRED YET");

  display.drawStr(3, 52, "This screen is a stub:");

  display.drawStr(3, 62, "BACK TO EXIT");

  display.sendBuffer();
}

// Wi-Fi list: three rows, strongest first, RSSI on the right so the column can
// be scanned at a glance. The name is clipped to 14 characters, which is what
// fits before the dBm figure.
void drawWifiScanPage() {

  char buf[24];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "WIFI SCAN");

  if (wifiScanRunning()) {
    display.drawStr(96, 9, "SCAN..");
  }

  else {
    snprintf(buf, sizeof(buf), "%d", apCount());
    display.drawStr(126 - display.getStrWidth(buf), 9, buf);
  }

  display.drawHLine(0, 12, 128);

  int count = apCount();

  if (count <= 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, wifiScanFailed() ? "SCAN FAILED" : "NO NETWORKS");

    display.drawStr(3, 44, wifiScanFailed() ? "CHECK WIFI" : "TRY AGAIN");

    display.sendBuffer();

    return;
  }

  if (wifiApIndex >= count) {
    wifiApIndex = count - 1;
  }

  if (wifiApTop > wifiApIndex) {
    wifiApTop = wifiApIndex;
  }

  if (wifiApTop < wifiApIndex - (MENU_VISIBLE - 1)) {
    wifiApTop = wifiApIndex - (MENU_VISIBLE - 1);
  }

  if (wifiApTop > count - MENU_VISIBLE) {
    wifiApTop = count - MENU_VISIBLE;
  }

  if (wifiApTop < 0) {
    wifiApTop = 0;
  }

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < MENU_VISIBLE; row++) {

    int idx = wifiApTop + row;

    if (idx >= count) {
      break;
    }

    const ApRecord* ap = apAt(idx);

    if (ap == nullptr) {
      break;
    }

    int y = 24 + row * MENU_ROW_H;

    if (idx == wifiApIndex) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    snprintf(buf, sizeof(buf), "%.14s", ap->ssid);

    display.drawStr(6, y, buf);

    snprintf(buf, sizeof(buf), "%d", ap->rssi);

    display.drawStr(124 - display.getStrWidth(buf), y, buf);

    display.setDrawColor(1);
  }

  display.setFont(u8g2_font_5x7_tf);

  if (wifiApTop > 0) {
    display.drawStr(110, 63, "^");
  }

  if (wifiApTop + MENU_VISIBLE < count) {
    display.drawStr(120, 63, "v");
  }

  display.sendBuffer();
}

// Detail page: everything the ESP32 exposes for one access point. The BSSID
// gets its own line because the full format is 17 characters, which is exactly
// what fits at 6 px per glyph.
void drawWifiApPage() {

  char buf[40];

  const ApRecord* ap = apAt(wifiApIndex);

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "AP INFO");

  snprintf(buf, sizeof(buf), "%d/%d", wifiApIndex + 1, apCount());

  display.drawStr(126 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (ap == nullptr) {

    display.drawStr(3, 26, "NO ACCESS POINT");

    display.sendBuffer();

    return;
  }

  snprintf(buf, sizeof(buf), "%.20s", ap->ssid);

  display.drawStr(3, 23, buf);

  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           ap->bssid[0], ap->bssid[1], ap->bssid[2],
           ap->bssid[3], ap->bssid[4], ap->bssid[5]);

  display.drawStr(3, 33, buf);

  snprintf(buf, sizeof(buf), "CH %d   RSSI %d dBm", ap->channel, ap->rssi);

  display.drawStr(3, 43, buf);

  snprintf(buf, sizeof(buf), "SEC  %s", wifiSecText(ap->security));

  display.drawStr(3, 53, buf);

  display.drawStr(3, 63, "UP/DN  NEXT AP");

  display.sendBuffer();
}

// Beacon view: three sub-pages over one sniffed frame. The PMF line is the
// headline — REQUIRED means a forged deauthentication frame is dropped by the
// access point itself, not just by the client.
void drawWifiApInfoPage() {

  char buf[48];

  const ApInfo& ap = apInfoData();

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "BEACON");

  snprintf(buf, sizeof(buf), "%d/3", apInfoPage + 1);

  display.drawStr(126 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (!ap.valid) {

    if (apInfoRunning()) {

      display.drawStr(3, 28, "LISTENING...");

      display.drawStr(3, 42, "WAIT FOR BEACON");
    }

    else {

      display.drawStr(3, 28, "NO BEACON SEEN");

      display.drawStr(3, 42, "TOO FAR? OK=RETRY");
    }

    display.sendBuffer();

    return;
  }

  switch (apInfoPage) {

    // ---------------- security ----------------
    case 0:

      snprintf(buf, sizeof(buf), "SEC   %s", apSecurityText(ap));
      display.drawStr(3, 23, buf);

      snprintf(buf, sizeof(buf), "GROUP %s", apCipherText(ap.groupCipher));
      display.drawStr(3, 33, buf);

      snprintf(buf, sizeof(buf), "PAIR  %s", apCipherText(ap.pairwiseCipher));
      display.drawStr(3, 43, buf);

      if (ap.akmExtra != 0) {
        snprintf(buf, sizeof(buf), "AKM   %s/%s", apAkmText(ap.akm),
                 apAkmText(ap.akmExtra));
      }

      else {
        snprintf(buf, sizeof(buf), "AKM   %s", apAkmText(ap.akm));
      }

      display.drawStr(3, 53, buf);

      snprintf(buf, sizeof(buf), "PMF   %s",
               ap.mfpr ? "REQUIRED" : (ap.mfpc ? "OPTIONAL" : "OFF"));

      display.drawStr(3, 63, buf);

      break;

    // ---------------- radio ----------------
    case 1:

      snprintf(buf, sizeof(buf), "CH %d   BW %s", ap.channel,
               ap.hasHt ? (ap.ht40 ? "20/40" : "20") : "20");
      display.drawStr(3, 23, buf);

      snprintf(buf, sizeof(buf), "BEACON %u ms",
               (unsigned)(ap.beaconInterval * 1024UL / 1000UL));
      display.drawStr(3, 33, buf);

      snprintf(buf, sizeof(buf), "DTIM %u   RSSI %d", ap.dtim, ap.rssi);
      display.drawStr(3, 43, buf);

      snprintf(buf, sizeof(buf), "RATE  up to %d Mbps", (int)ap.maxRate);
      display.drawStr(3, 53, buf);

      snprintf(buf, sizeof(buf), "COUNTRY %s", ap.hasCountry ? ap.country : "--");
      display.drawStr(3, 63, buf);

      break;

    // ---------------- capabilities and vendor elements ----------------
    default:

      snprintf(buf, sizeof(buf), "ESS %s  PRIV %s",
               (ap.capability & 0x0001) ? "Y" : "n",
               (ap.capability & 0x0010) ? "Y" : "n");
      display.drawStr(3, 23, buf);

      snprintf(buf, sizeof(buf), "SHORT-SLOT %s",
               (ap.capability & 0x0400) ? "Y" : "n");
      display.drawStr(3, 33, buf);

      snprintf(buf, sizeof(buf), "VENDOR IE %d", ap.vendorCount);
      display.drawStr(3, 43, buf);

      // Only two OUIs fit below the counter line; the rest is summarised by
      // the count above instead of being squeezed in.
      for (int i = 0; i < ap.vendorCount && i < 2; i++) {

        snprintf(buf, sizeof(buf), "%02X:%02X:%02X",
                 ap.vendorOui[i][0], ap.vendorOui[i][1], ap.vendorOui[i][2]);

        display.drawStr(3, 53 + i * 10, buf);
      }

      break;
  }

  display.sendBuffer();
}

// Access point switch: this board as a tiny local network. The credentials are
// generated per board and live in NVS, so this page is also where they are read
// off when a phone asks for them.
void drawWifiApModePage() {

  char buf[32];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "ACCESS POINT");

  const char* state = apRunning() ? "ON" : "OFF";

  display.drawStr(126 - display.getStrWidth(state), 9, state);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  snprintf(buf, sizeof(buf), "SSID  %s", apSsid());
  display.drawStr(3, 23, buf);

  snprintf(buf, sizeof(buf), "PASS  %s", apPassword());
  display.drawStr(3, 33, buf);

  if (apRunning()) {

    int clients = apClients();

    if (clients > 0) {
      snprintf(buf, sizeof(buf), "CLIENT %d JOINED", clients);
    }

    else {
      // The idle timer only runs while nobody is connected, so the countdown is
      // the honest answer to "how long have I got before this shuts down".
      unsigned long left = apIdleSecondsLeft();
      snprintf(buf, sizeof(buf), "IDLE   OFF IN %lu:%02lu",
               left / 60UL, left % 60UL);
    }
  }

  else {
    snprintf(buf, sizeof(buf), "AP IS OFF");
  }

  display.drawStr(3, 43, buf);

  display.drawStr(3, 53, apRunning() ? "OK = STOP   UP = QR"
                                     : "OK = START");

  display.drawStr(3, 63, "HOLD OK = NEW PASS");

  display.sendBuffer();
}

// Join QR: "WIFI:T:WPA;S:<ssid>;P:<pass>;;" - iOS and Android cameras both
// join straight from it, so the random password never has to be typed by hand.
// The symbol fills the panel, which is the whole reason the string is kept
// short: 29 modules at 2 px still fit, 33 modules would not.
void drawWifiApQrPage() {

  if (!apRunning()) {

    // Cleared so that starting the access point again redraws the symbol.
    qrDrawn = false;

    display.clearBuffer();

    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(3, 9, "JOIN QR");
    display.drawHLine(0, 12, 128);

    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(3, 30, "ACCESS POINT IS OFF");
    display.drawStr(3, 44, "START IT FIRST");

    display.sendBuffer();

    return;
  }

  if (qrDrawn) {
    return;
  }

  qrDrawn = true;

  drawQrPayload(apQrPayload());
}

// OTA page. The panel is the one display guaranteed to be next to the board
// while somebody else's laptop is uploading, so it mirrors the uploader: same
// bar, same percentage, same "do not power off". No credentials are shown here
// on purpose - the access point is the one from the Access Point page, and this
// screen is not a place to leave a password lying around.
void drawOtaPage() {

  char buf[40];

  OtaPhase phase = otaPhase();

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "OTA UPDATE");

  const char* tag = "--";

  switch (phase) {

    case OTA_WAITING:   tag = "WAIT";  break;
    case OTA_READY:     tag = "READY"; break;
    case OTA_RECEIVING: tag = "RX";    break;
    case OTA_DONE:      tag = "DONE";  break;
    case OTA_FAILED:    tag = "FAIL";  break;
    default:                            break;
  }

  display.drawStr(126 - display.getStrWidth(tag), 9, tag);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  // ---------------- aborted ----------------
  if (phase == OTA_FAILED) {

    display.drawStr(3, 24, "UPDATE FAILED");

    snprintf(buf, sizeof(buf), "%.20s", otaErrorText());
    display.drawStr(3, 36, buf);

    display.drawStr(3, 50, "NOTHING WAS CHANGED");

    display.drawStr(3, 63, "BACK = EXIT");

    display.sendBuffer();

    return;
  }

  // ---------------- written, reboot pending ----------------
  if (phase == OTA_DONE) {

    display.drawStr(3, 26, "IMAGE WRITTEN");
    display.drawStr(3, 38, "REBOOTING...");

    drawProgressBar(3, 48, 122, 8, 100);

    display.sendBuffer();

    return;
  }

  // ---------------- upload in flight ----------------
  if (phase == OTA_RECEIVING) {

    int pct = otaPercent();

    drawProgressBar(3, 18, 122, 9, pct);

    snprintf(buf, sizeof(buf), "%d%%   %lu/%lu KB", pct,
             otaWritten() / 1024UL, otaTotal() / 1024UL);
    display.drawStr(3, 37, buf);

    display.drawStr(3, 50, "SENDING FIRMWARE");

    display.drawStr(3, 63, "DO NOT POWER OFF");

    display.sendBuffer();

    return;
  }

  // ---------------- waiting for a client, or ready for the upload ----------
  // 16 characters at 6 px: this is what fits, "192.168.4.1:8080".
  snprintf(buf, sizeof(buf), "%s:%u", otaIp(), (unsigned)OTA_PORT);
  display.drawStr(3, 23, buf);

  if (phase == OTA_READY) {

    display.drawStr(3, 35, "CLIENT CONNECTED");
    display.drawStr(3, 47, "SEND .BIN TO /update");
    display.drawStr(3, 63, "DO NOT POWER OFF");
  }

  else {

    display.drawStr(3, 35, "WAITING FOR PC");
    display.drawStr(3, 47, "JOIN THE AP FIRST");
    display.drawStr(3, 63, "BACK = CANCEL");
  }

  display.sendBuffer();
}

// Channel monitor: thirteen bars, one per 2.4 GHz channel. The bar of the
// channel being sampled is drawn as an outline so the sweep is visible as it
// moves; every other bar is the count from the previous pass over that channel.
// The scale is relative to the busiest channel, because absolute frame counts
// depend on how many networks are around and would be unreadable otherwise.
void drawChannelMonitorPage() {

  char buf[16];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "CHANNEL MON");

  if (cmPaused()) {

    display.drawStr(125 - display.getStrWidth("PAUSED"), 9, "PAUSED");
  }

  else {

    snprintf(buf, sizeof(buf), "%d/s", (int)cmFramesPerSecond());

    display.drawStr(125 - display.getStrWidth(buf), 9, buf);
  }

  display.drawHLine(0, 12, 128);

  const int base = 52;   // bars grow upwards from here
  const int top  = 20;   // tallest bar ends here

  int maxv = cmSweepMax();

  // A quiet band would otherwise scale a single frame to full height
  if (maxv < 3) {
    maxv = 3;
  }

  int now = cmCurrentChannel() - 1;

  for (int i = 0; i < CM_CHANNELS; i++) {

    int x = 5 + i * 9;

    int v = cmFramesAt(i);

    int h = (v * (base - top)) / maxv;

    if (v > 0 && h < 1) {
      h = 1;
    }

    if (i == now && !cmPaused()) {

      // Growing bar under the sweep: outline, plus a dot while it is still empty
      if (h > 0) {
        display.drawFrame(x, base - h, 8, h);
      }

      else {
        display.drawPixel(x + 4, base - 1);
      }
    }

    else if (h > 0) {

      display.drawBox(x, base - h, 8, h);
    }
  }

  // Channel numbers along the bottom. 4x6 is the only size that fits at a 9 px
// pitch, and two digits take 8 px of it, so only the odd channels are labelled:
// "10" and "11" side by side would read as one number.
  display.setFont(u8g2_font_4x6_tf);

  for (int i = 0; i < CM_CHANNELS; i += 2) {

    snprintf(buf, sizeof(buf), "%d", i + 1);

    int w = display.getStrWidth(buf);

    display.drawStr(5 + i * 9 + (8 - w) / 2, 62, buf);
  }

  display.sendBuffer();
}

// Wi-Fi analyzer: the waterfall. Channel 13 at the top, channel 1 at the
// bottom, so the axis runs with frequency, and one column per completed sweep.
// Each cell is 2 x 3 px and the level decides how many of the three rows are
// lit - the panel is monochrome, so density has to be shown as coverage.
void drawWifiAnalyzerPage() {

  char buf[16];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "WIFI ANALYZER");

  int busyCh = waBusyChannel();

  if (busyCh > 0) {
    snprintf(buf, sizeof(buf), "BUSY %d", busyCh);
  }

  else {
    snprintf(buf, sizeof(buf), "----");
  }

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  const int x0    = 10;   // chart runs from here to the right edge
  const int rowH  = 3;    // three pixels per channel
  const int chartTop = 18;

  // Row 0 is channel 13: frequency grows upwards on the panel
  auto rowTop = [&](int channel) {
    return chartTop + (WA_CHANNELS - channel) * rowH;
  };

  int cols = waFilled();

  for (int c = 0; c < cols; c++) {

    int x = x0 + c * 2;

    for (int ch = 1; ch <= WA_CHANNELS; ch++) {

      int level = waLevel(c, ch - 1);

      int y = rowTop(ch);

      for (int k = 0; k < level; k++) {
        display.drawHLine(x, y + k, 2);
      }
    }
  }

  // Axis hints only: 4x6 labels on every row would collide, three are enough
  display.setFont(u8g2_font_4x6_tf);

  snprintf(buf, sizeof(buf), "%d", WA_CHANNELS);
  display.drawStr(2, rowTop(WA_CHANNELS) + 4, buf);

  display.drawStr(4, rowTop(7) + 4, "7");

  display.drawStr(4, rowTop(1) + 4, "1");

  display.sendBuffer();
}

#if HL_ENABLE_BT

// BLE device label: the advertised name when there is one, otherwise the last
// three address bytes. Plenty of devices never send a name, and an empty row
// tells nobody anything.
static void bleLabel(const BleDevice* d, char* out, size_t size) {

  if (d == nullptr) {
    snprintf(out, size, "?");
    return;
  }

  if (d->name[0] != 0) {
    snprintf(out, size, "%.13s", d->name);
  }

  else {
    snprintf(out, size, "%02X%02X%02X", d->addr[3], d->addr[4], d->addr[5]);
  }
}

void drawBleScanPage() {

  char buf[24];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "BLE SCAN");

  int count = bleVisibleCount();

  snprintf(buf, sizeof(buf), "%d", count);

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, bleScanRunning() ? "LISTENING" : "SCAN NOT RUNNING");
    display.drawStr(3, 44, "NO DEVICES YET");

    display.sendBuffer();

    return;
  }

  if (bleIndex >= count) {
    bleIndex = count - 1;
  }

  if (bleTop > bleIndex) {
    bleTop = bleIndex;
  }

  if (bleTop < bleIndex - (MENU_VISIBLE - 1)) {
    bleTop = bleIndex - (MENU_VISIBLE - 1);
  }

  if (bleTop > count - MENU_VISIBLE) {
    bleTop = count - MENU_VISIBLE;
  }

  if (bleTop < 0) {
    bleTop = 0;
  }

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < MENU_VISIBLE; row++) {

    int idx = bleTop + row;

    if (idx >= count) {
      break;
    }

    const BleDevice* d = bleVisibleAt(idx);

    if (d == nullptr) {
      break;
    }

    int y = 24 + row * MENU_ROW_H;

    if (idx == bleIndex) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    bleLabel(d, buf, sizeof(buf));

    display.drawStr(6, y, buf);

    snprintf(buf, sizeof(buf), "%d", d->rssi);

    display.drawStr(124 - display.getStrWidth(buf), y, buf);

    display.setDrawColor(1);
  }

  if (bleTop > 0) {
    display.drawStr(110, 63, "^");
  }

  if (bleTop + MENU_VISIBLE < count) {
    display.drawStr(120, 63, "v");
  }

  display.sendBuffer();
}

// Device detail. Page 1 is identity and radio, page 2 is the payload the
// device put in its advertisement, and pages 3-4 are the raw bytes: eight per
// line, thirty-two per page. The raw pages are the only place a service data
// field the decoder does not understand is still readable.
void drawBleDevPage() {

  char buf[40];

  const BleDevice* d = bleByAddr(bleDevAddr);

  if (!bleDevSet || d == nullptr) {

    display.clearBuffer();

    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(3, 9, "DEVICE");
    display.drawHLine(0, 12, 128);

    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(3, 30, "DEVICE GONE");
    display.drawStr(3, 44, "BACK = LIST");

    display.sendBuffer();

    return;
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "DEVICE");

  snprintf(buf, sizeof(buf), "%d/4", bleDevPage + 1);
  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  display.setFont(u8g2_font_5x7_tf);

  if (bleDevPage >= 2) {

    // Raw AD payload, eight bytes per line, two pages of thirty-two. This is
    // the part the parser did not interpret: manufacturer specifics, service
    // data, Apple Continuity subtypes, anything the fixed fields above drop.
    int first = (bleDevPage == 2) ? 0 : 32;

    if (d->rawLen == 0) {

      display.drawStr(3, 30, "NO RAW PAYLOAD");
      display.drawStr(3, 44, "DEVICE SENT NAME ONLY");

      display.sendBuffer();

      return;
    }

    if (first >= d->rawLen) {

      display.drawStr(3, 30, "NO MORE BYTES");
      display.sendBuffer();

      return;
    }

    snprintf(buf, sizeof(buf), "RAW %u B  %u-%u",
             (unsigned)d->rawLen,
             (unsigned)first,
             (unsigned)((first + 31 < d->rawLen) ? first + 31 : d->rawLen - 1));

    display.drawStr(3, 23, buf);

    for (int line = 0; line < 4; line++) {

      int pos = first + line * 8;

      if (pos >= d->rawLen) {
        break;
      }

      int n = d->rawLen - pos;

      if (n > 8) {
        n = 8;
      }

      int used = 0;

      for (int i = 0; i < n; i++) {

        used += snprintf(buf + used, sizeof(buf) - used, "%02X%s",
                         d->raw[pos + i], (i + 1 < n) ? " " : "");
      }

      display.drawStr(3, 33 + line * 10, buf);
    }

    display.sendBuffer();

    return;
  }

  if (bleDevPage == 0) {

    snprintf(buf, sizeof(buf), "NAME %.12s", d->name[0] ? d->name : "-");
    display.drawStr(3, 23, buf);

    btAddrText(d->addr, buf);
    snprintf(buf, sizeof(buf), "ADDR %s", buf);
    display.drawStr(3, 33, buf);

    snprintf(buf, sizeof(buf), "TYPE %s %s", d->addrType ? "RAND" : "PUBLIC",
             d->connectable ? "CONN" : "NOCON");
    display.drawStr(3, 43, buf);

    if (d->hasTx) {
      snprintf(buf, sizeof(buf), "RSSI %d TX %d", d->rssi, d->txPower);
    }

    else {
      snprintf(buf, sizeof(buf), "RSSI %d", d->rssi);
    }

    display.drawStr(3, 53, buf);

    snprintf(buf, sizeof(buf), "SEEN %u ADV %s", (unsigned)d->seen,
             bleAdvTypeText(d->advType));
    display.drawStr(3, 63, buf);
  }

  else if (d->beacon == BLE_BC_IBEACON) {

    snprintf(buf, sizeof(buf), "BEACON IBEACON");   // fixed label
    display.drawStr(3, 23, buf);

    // The UUID is 16 bytes; 8 per line keeps it inside 128 px
    snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X%02X%02X",
             d->uuid[0], d->uuid[1], d->uuid[2], d->uuid[3],
             d->uuid[4], d->uuid[5], d->uuid[6], d->uuid[7]);
    display.drawStr(3, 33, buf);

    snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X%02X%02X",
             d->uuid[8], d->uuid[9], d->uuid[10], d->uuid[11],
             d->uuid[12], d->uuid[13], d->uuid[14], d->uuid[15]);
    display.drawStr(3, 43, buf);

    snprintf(buf, sizeof(buf), "MAJOR %u  MINOR %u", d->major, d->minor);
    display.drawStr(3, 53, buf);

    display.drawStr(3, 63, "APPLE 4C:00");
  }

  else if (d->beacon == BLE_BC_EDDY_URL) {

    snprintf(buf, sizeof(buf), "BEACON EDDY-URL");
    display.drawStr(3, 23, buf);

    // A URL is the payload worth reading, so it gets two lines of it
    display.drawStr(3, 35, d->url);

    int len = (int)strlen(d->url);

    if (len > 24) {
      display.drawStr(3, 45, d->url + 24);
    }

    snprintf(buf, sizeof(buf), "RSSI %d", d->rssi);
    display.drawStr(3, 63, buf);
  }

  else {

    if (d->beacon != BLE_BC_NONE) {
      snprintf(buf, sizeof(buf), "BEACON %s", bleBeaconText(d->beacon));
    }

    else {
      snprintf(buf, sizeof(buf), "BEACON NONE");
    }

    display.drawStr(3, 23, buf);

    snprintf(buf, sizeof(buf), "FLAGS %02X", d->flags);
    display.drawStr(3, 33, buf);

    snprintf(buf, sizeof(buf), "SERVICES %u", d->svcCount);
    display.drawStr(3, 43, buf);

    if (d->hasMfg) {
      snprintf(buf, sizeof(buf), "MFG %02X%02X", d->mfgOui[0], d->mfgOui[1]);
    }

    else {
      snprintf(buf, sizeof(buf), "MFG -");
    }

    display.drawStr(3, 53, buf);

    snprintf(buf, sizeof(buf), "ADV %s", bleAdvTypeText(d->advType));
    display.drawStr(3, 63, buf);
  }

  display.sendBuffer();
}

// Explorer: everything the table holds, most advertisements first. A phone that
// has been around all afternoon is at the top; the thing that chirped once and
// left is at the bottom.
void drawBleExplorerPage() {

  char buf[24];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "EXPLORER");

  int count = bleKnownCount();

  snprintf(buf, sizeof(buf), "%d", count);

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, "NOTHING SEEN");
    display.drawStr(3, 44, "OPEN BLE SCAN");

    display.sendBuffer();

    return;
  }

  if (bleIndex >= count) {
    bleIndex = count - 1;
  }

  if (bleTop > bleIndex) {
    bleTop = bleIndex;
  }

  if (bleTop < bleIndex - (MENU_VISIBLE - 1)) {
    bleTop = bleIndex - (MENU_VISIBLE - 1);
  }

  if (bleTop > count - MENU_VISIBLE) {
    bleTop = count - MENU_VISIBLE;
  }

  if (bleTop < 0) {
    bleTop = 0;
  }

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < MENU_VISIBLE; row++) {

    int idx = bleTop + row;

    if (idx >= count) {
      break;
    }

    const BleDevice* d = bleKnownAt(idx);

    if (d == nullptr) {
      break;
    }

    int y = 24 + row * MENU_ROW_H;

    if (idx == bleIndex) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    bleLabel(d, buf, sizeof(buf));

    display.drawStr(6, y, buf);

    // Advertisement count, and whether it is still around
    snprintf(buf, sizeof(buf), "x%u%s", (unsigned)d->seen,
             (millis() - d->lastSeen <= BLE_VISIBLE_MS) ? "" : "?");

    display.drawStr(124 - display.getStrWidth(buf), y, buf);

    display.setDrawColor(1);
  }

  display.sendBuffer();
}

// Beacon lab: only devices whose advertisement decoded as a beacon. iBeacon
// store tags, Eddystone URL tags, AltBeacon - whatever is around, with the
// payload one OK press away.
void drawBleBeaconPage() {

  char buf[24];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "BEACON LAB");

  int count = bleBeaconCount();

  snprintf(buf, sizeof(buf), "%d", count);

  display.drawStr(125 - display.getStrWidth(buf), 9, buf);

  display.drawHLine(0, 12, 128);

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, "NO BEACONS");
    display.drawStr(3, 44, "IBEACON / EDDYSTONE");

    display.sendBuffer();

    return;
  }

  if (bleIndex >= count) {
    bleIndex = count - 1;
  }

  if (bleTop > bleIndex) {
    bleTop = bleIndex;
  }

  if (bleTop < bleIndex - (MENU_VISIBLE - 1)) {
    bleTop = bleIndex - (MENU_VISIBLE - 1);
  }

  if (bleTop > count - MENU_VISIBLE) {
    bleTop = count - MENU_VISIBLE;
  }

  if (bleTop < 0) {
    bleTop = 0;
  }

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < MENU_VISIBLE; row++) {

    int idx = bleTop + row;

    if (idx >= count) {
      break;
    }

    const BleDevice* d = bleBeaconAt(idx);

    if (d == nullptr) {
      break;
    }

    int y = 24 + row * MENU_ROW_H;

    if (idx == bleIndex) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    display.drawStr(6, y, bleBeaconText(d->beacon));

    snprintf(buf, sizeof(buf), "%02X%02X", d->addr[4], d->addr[5]);

    display.drawStr(124 - display.getStrWidth(buf), y, buf);

    display.setDrawColor(1);
  }

  display.sendBuffer();
}

// Signal page: RSSI of one device, sampled twice a second. The scale is fixed
// at -40 .. -100 dBm rather than auto-scaled, otherwise a walk across the room
// would look like a flat line: without a fixed axis every graph looks dramatic.
void drawBleSignalPage() {

  char buf[24];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "BLE RSSI");

  const BleDevice* d = blePinned();

  if (d != nullptr) {

    snprintf(buf, sizeof(buf), "%d", d->rssi);

    display.drawStr(125 - display.getStrWidth(buf), 9, buf);
  }

  display.drawHLine(0, 12, 128);

  if (d == nullptr) {

    display.setFont(u8g2_font_5x7_tf);

    display.drawStr(3, 30, "NO DEVICE PINNED");
    display.drawStr(3, 44, "OPEN BLE SCAN");
    display.drawStr(3, 58, "OK ON A DEVICE");

    display.sendBuffer();

    return;
  }

  const int top = 22;      // -40 dBm
  const int bottom = 52;   // -100 dBm
  const int x0 = 3;

  // Reference lines at -40, -70 and -100
  display.drawHLine(x0, top, 122);
  display.drawHLine(x0, (top + bottom) / 2, 122);
  display.drawHLine(x0, bottom, 122);

  int len = bleHistLen();

  int prevX = 0;
  int prevY = 0;

  for (int i = 0; i < len; i++) {

    int rssi = bleHistAt(i);

    if (rssi < -100) {
      rssi = -100;
    }

    if (rssi > -40) {
      rssi = -40;
    }

    int x = x0 + i * 2;
    int y = top + ((rssi + 40) * (bottom - top)) / -60;

    // A gap in the history means the device was not heard: no line there
    if (i > 0) {
      display.drawLine(prevX, prevY, x, y);
    }

    else {
      display.drawPixel(x, y);
    }

    prevX = x;
    prevY = y;
  }

  // Empty right side: keep the baseline visible so the frame does not look broken
  if (len * 2 < 122) {
    display.drawHLine(x0 + len * 2, bottom, 122 - len * 2);
  }

  display.setFont(u8g2_font_5x7_tf);

  bleLabel(d, buf, sizeof(buf));

  display.drawStr(3, 63, buf);

  if (!blePinAlive()) {
    display.drawStr(96, 63, "LOST");
  }

  display.sendBuffer();
}

// Classic inquiry. This is the other radio: no advertisement, no payload, just
// address, name, class of device and RSSI - what a device answers when asked
// who is around.
void drawBtClassicPage() {

  char buf[24];

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 9, "BT CLASSIC");

  if (btClassicRunning()) {
    display.drawStr(125 - display.getStrWidth("SCAN.."), 9, "SCAN..");
  }

  else {
    snprintf(buf, sizeof(buf), "%d", btClassicCount());
    display.drawStr(125 - display.getStrWidth(buf), 9, buf);
  }

  display.drawHLine(0, 12, 128);

  int count = btClassicCount();

  if (count == 0) {

    display.setFont(u8g2_font_5x7_tf);

    if (btClassicRunning()) {
      display.drawStr(3, 30, "INQUIRY RUNNING");
      display.drawStr(3, 44, "ABOUT 10 SECONDS");
    }

    else {
      display.drawStr(3, 30, "NO DEVICES");
      display.drawStr(3, 44, "OK = SCAN AGAIN");
    }

    display.drawStr(3, 60, "BACK = MENU");

    display.sendBuffer();

    return;
  }

  if (btIndex >= count) {
    btIndex = count - 1;
  }

  if (btTop > btIndex) {
    btTop = btIndex;
  }

  if (btTop < btIndex - (MENU_VISIBLE - 1)) {
    btTop = btIndex - (MENU_VISIBLE - 1);
  }

  if (btTop > count - MENU_VISIBLE) {
    btTop = count - MENU_VISIBLE;
  }

  if (btTop < 0) {
    btTop = 0;
  }

  display.setFont(u8g2_font_5x7_tf);

  for (int row = 0; row < MENU_VISIBLE; row++) {

    int idx = btTop + row;

    if (idx >= count) {
      break;
    }

    const BtDevice* d = btClassicAt(idx);

    if (d == nullptr) {
      break;
    }

    int y = 24 + row * MENU_ROW_H;

    if (idx == btIndex) {

      display.drawBox(1, y - 8, 126, 12);

      display.setDrawColor(0);
    }

    if (d->name[0] != 0) {
      snprintf(buf, sizeof(buf), "%.13s", d->name);
    }

    else {
      snprintf(buf, sizeof(buf), "%02X%02X%02X", d->bda[3], d->bda[4], d->bda[5]);
    }

    display.drawStr(6, y, buf);

    // Class of device is what tells a headset from a phone when both are unnamed
    display.drawStr(72, y, btClassText(d->cod));

    snprintf(buf, sizeof(buf), "%d", d->rssi);

    display.drawStr(124 - display.getStrWidth(buf), y, buf);

    display.setDrawColor(1);
  }

  display.sendBuffer();
}

#endif

// ----------------------------------------------------------
// App mounting
//
// The one entry point the menu uses for registry owned screens. Page first, then
// the loader: gotoPage(APP_PAGE) stops every front end because APP_PAGE belongs
// to no radio family, which leaves hlAppMount() free to reserve exactly what the
// app asked for and call its enter() against a quiet radio.
// ----------------------------------------------------------
bool openApp(const char* appId) {

  const hl_app_t* app = hlAppFind(appId);

  if (app == nullptr) {

    Serial.printf("[app] unknown or incompatible: %s\n",
                  appId != nullptr ? appId : "?");

    return false;
  }

  gotoPage(APP_PAGE);

  if (!hlAppMount(app)) {

    gotoPage(MENU_PAGE);   // refused: never leave the user on a blank screen

    return false;
  }

  return true;
}
