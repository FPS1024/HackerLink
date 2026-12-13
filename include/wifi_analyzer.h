#ifndef HL_WIFI_ANALYZER_H
#define HL_WIFI_ANALYZER_H

#include <Arduino.h>

// ==========================================================
// Wi-Fi analyzer: the channel monitor plotted against time.
//
// Each sweep of channels 1-13 becomes one column of a waterfall, so density
// that a bar chart averages away - a beacon burst every 100 ms, a channel that
// only lights up when someone opens the microwave - stays visible as streaks.
//
// Age runs left to right: the newest column is on the right edge and the whole
// picture slides one step every WA_COLS x WA_DWELL_MS ... in practice about
// one column every 0.6 s.
// ==========================================================

const int WA_CHANNELS = 13;   // columns of the waterfall = 2.4 GHz channels
const int WA_COLS     = 59;   // history depth, one column per sweep
const int WA_LEVELS   = 4;    // 0 empty, 1-3 increasing density

void waEnter();
void waLeave();

// True while the analyzer owns the Wi-Fi front end.
bool waRunning();
void waPoll();                // call from loop()
void waReset();               // drop the history, keep sweeping

uint8_t waLevel(int col, int channelIndex);   // col 0 = oldest, channelIndex 0 = ch 1
int     waFilled();                           // columns collected so far
int     waBusyChannel();                      // busiest channel of the last sweep, 0 = none
float   waFramesPerSecond();                  // averaged over the last sweep

#endif