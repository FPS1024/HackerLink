#ifndef HL_STORAGE_H
#define HL_STORAGE_H

#include <Arduino.h>

// Packet mode capture log
void saveCaptureLog();
void loadCaptureLog();
void addCaptureEvent(uint8_t type, int rssi, const uint8_t* payload, int length);
void deleteSelectedCapture();

// Records (whole bursts of edges)
void saveBursts();
void loadBursts();
void deleteFrame(int index);

// Replay settings and band
void saveTxSettings();
void loadTxSettings();

#endif
