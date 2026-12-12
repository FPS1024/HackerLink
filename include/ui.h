#ifndef HL_UI_H
#define HL_UI_H

#include <Arduino.h>
#include "types.h"
#include "menu.h"

// Button scanning; debouncing and long press are handled inside
void pollButtons();
void handleButton(int key);

// Page switch; reconfigures the radio for the new page
void gotoPage(Page page);

// Drawing
void drawSplash();
void drawHexByte(int x, int y, uint8_t value);
void drawScrollingMenu(const char* title, const char* badge,
                       const MenuEntry* entries, int count,
                       int selected, int& top);
void drawMenu();
void drawOokRxPage();
void drawTxSettings();
void drawLabelPage();
void drawFrameDeletePage();
void drawOokListPage();
void drawListeningPage();
void drawCaptureLog();
void drawDeleteConfirm();
void drawTransmitPage();
void drawSystemInfo();
void drawAbout();
void drawMonitorPage();
void drawDeviceManagerPage();
void drawPlaceholderPage();
void drawWifiScanPage();
void drawWifiApPage();
void drawWifiApInfoPage();
void drawWifiApModePage();
void drawWifiApQrPage();
void drawChannelMonitorPage();
void drawWifiAnalyzerPage();
#if HL_ENABLE_BT
void drawBleScanPage();
void drawBleDevPage();
void drawBleExplorerPage();
void drawBleBeaconPage();
void drawBleSignalPage();
void drawBtClassicPage();
#endif
void drawOtaPage();

const char* modeText();

#endif
