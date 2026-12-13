#ifndef HL_RADIO_H
#define HL_RADIO_H

#include <Arduino.h>

// Band handling
float bandFreq();     // current band in MHz
void  applyBand();    // full Init() on bandFreq(), then re-enter the page mode
void  saveBand();     // persist bandIndex to NVS
void  loadBand();     // restore bandIndex from NVS

// Chip init
void initRadio();

// Mode switching; each one reconfigures the CC1101 from scratch
void radioEnterPacketRx();
void radioEnterOokRx();
void radioEnterOokTx();

// Stop the sub-GHz front end and mark it idle. rawDisarm() alone detaches the
// ISR but leaves radioMode pointing at the old mode, which would make the
// activity ABI (and its LED) report a radio that is no longer running.
void radioIdle();

// Polling, called from loop()
void pollPackets();
void updateRadio();

// Send one test packet (packet mode)
void transmitTestPacket();

#endif
