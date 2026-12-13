#ifndef HL_CHAN_MON_H
#define HL_CHAN_MON_H

#include <Arduino.h>

// ==========================================================
// Channel monitor, 2.4 GHz.
//
// One radio cannot watch thirteen channels at the same time, so this walks
// them: park on a channel, count what the promiscuous callback reports, move
// on. A full sweep takes 13 x CM_DWELL_MS, and every bar is replaced as its
// channel comes round again, so the chart fills from the left on each pass.
//
// This is the spectrum view - how much traffic sits on each channel right now.
// The analyzer is the same radio work plotted against time.
// ==========================================================

const int CM_CHANNELS = 13;   // channels 1-13, the whole 2.4 GHz band here

void cmEnter();
void cmLeave();
void cmPoll();                // call from loop()

bool cmPaused();
void cmTogglePause();

// True while the monitor owns the Wi-Fi front end (paused still owns it: the
// radio is on, only the counting stops). Used by the radio activity ABI.
bool cmRunning();

int      cmFramesAt(int index);   // frames in the bar of channel index+1
int      cmSweepMax();            // tallest bar of the current picture
int      cmCurrentChannel();      // 1-13, the one being sampled right now
uint32_t cmSweepCount();
float    cmFramesPerSecond();     // averaged over the last full sweep

#endif