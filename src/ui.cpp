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

  switch (page) {

    case OOK_RX_PAGE:
      radioEnterOokRx();
      break;

    case OOK_LIST_PAGE:
    case TX_SET_PAGE:
    case LABEL_PAGE:
    case FRAME_DELETE_PAGE:
      rawDisarm();
      break;

    case LISTENING_PAGE:
    case TRANSMIT_PAGE:
      radioEnterPacketRx();
      break;

    case MENU_PAGE:
      // Leaving a live screen always restores the default: store what you hear
      captureEnabled = true;
      rawDisarm();
      break;

    case MONITOR_PAGE:
      // Cross-module live view: listen, never store
      captureEnabled = false;
      radioEnterOokRx();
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
  if (currentPage == OOK_RX_PAGE) {

    if (key == 2) {
      rawDisarm();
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
  if (currentPage == ABOUT_PAGE) {

    if (key == 2) {
      menuOpen(MENU_MAIN);
    }

    else if (key == 3) {
      gotoPage(QR_PAGE);
    }

    return;
  }

  // QR CODE
  if (currentPage == QR_PAGE) {

    if (key == 2) {
      gotoPage(ABOUT_PAGE);
    }

    return;
  }

  // SYSTEM INFO (paged)
  if (currentPage == SYSTEM_INFO) {

    if (key == 0) {
      sysInfoPage = (sysInfoPage + SYSINFO_PAGES - 1) % SYSINFO_PAGES;
    }

    else if (key == 1 || key == 3) {
      sysInfoPage = (sysInfoPage + 1) % SYSINFO_PAGES;
    }

    else if (key == 2) {
      gotoPage(MENU_PAGE);
    }

    return;
  }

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
                              currentPage == OOK_LIST_PAGE)) {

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
}

// Original look (5x7 font, 10 px spacing) is kept, only a 3-row window is added:
// the selection stays visible; ^ / v on the right hint at more content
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

  if (top > selected) {
    top = selected;
  }

  if (top < selected - (MENU_VISIBLE - 1)) {
    top = selected - (MENU_VISIBLE - 1);
  }

  if (top > count - MENU_VISIBLE) {
    top = count - MENU_VISIBLE;
  }

  if (top < 0) {
    top = 0;
  }

  display.clearBuffer();

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(3, 10, title);

  if (badge != nullptr) {
    display.drawStr(128 - display.getStrWidth(badge) - 2, 10, badge);
  }

  display.drawHLine(0, 13, 128);

  display.setFont(u8g2_font_6x10_tf);

  for (int row = 0; row < MENU_VISIBLE; row++) {

    int idx = top + row;

    if (idx >= count) {
      break;
    }

    int y = 24 + row * MENU_ROW_H;

    if (idx == selected) {

      display.drawBox(1, y - 9, 126, 12);

      display.setDrawColor(0);
    }

    display.drawStr(6, y, entries[idx].label);

    display.setDrawColor(1);
  }

  display.setFont(u8g2_font_5x7_tf);

  if (top > 0) {
    display.drawStr(110, 63, "^");
  }

  if (top + MENU_VISIBLE < count) {
    display.drawStr(120, 63, "v");
  }

  display.sendBuffer();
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

      snprintf(buf, sizeof(buf), "FLASH %luMB  PSRAM %s",
               (unsigned long)(ESP.getFlashChipSize() / (1024UL * 1024UL)),
               (ESP.getPsramSize() > 0) ? "yes" : "no");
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
      // The sketch lives in the app partition; free sketch space is the rest of
      // that partition, i.e. what an OTA image could still use. Together they
      // are the budget the bar is measured against.
      uint32_t used = ESP.getSketchSize();
      uint32_t freeSpace = ESP.getFreeSketchSpace();
      uint32_t total = used + freeSpace;

      int pct = 0;

      if (total > 0) {
        pct = (int)((uint64_t)used * 100 / total);
      }

      display.drawStr(3, 22, "APP FLASH");

      snprintf(buf, sizeof(buf), "%d%%", pct);

      display.drawStr(128 - display.getStrWidth(buf) - 3, 22, buf);

      drawProgressBar(3, 25, 122, 10, pct);

      snprintf(buf, sizeof(buf), "USED  %lu / %lu KB",
               (unsigned long)(used / 1024), (unsigned long)(total / 1024));
      display.drawStr(3, 45, buf);

      snprintf(buf, sizeof(buf), "FREE  %lu KB",
               (unsigned long)(freeSpace / 1024));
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

void drawQrPage() {

  // drawQrCode() renders once and then just keeps the panel as it is;
  // qrDrawn is cleared by gotoPage() every time the page is entered.
  if (qrDrawn) {
    return;
  }

  drawQrCode();
}

void drawAbout() {

  display.clearBuffer();

  // Defensive: the QR page draws with colour 0 and restores 1, but text here
  // must never be rendered in black.
  display.setDrawColor(1);

  display.setFont(u8g2_font_6x10_tf);

  display.drawStr(2, 10, "ABOUT HACKERLINK");

  display.drawHLine(0, 13, 128);

  display.setFont(u8g2_font_5x7_tf);

  display.drawStr(3, 22, "HACKERLINK");
  display.drawStr(3, 33, "MODEL: " HW_MODEL);
  display.drawStr(3, 44, "FIRMWARE: V" FW_VERSION);
  display.drawStr(3, 55, "BUILD " __DATE__);
  display.drawStr(3, 63, "OK: QR CODE");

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
