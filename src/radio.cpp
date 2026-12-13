#include "../include/app.h"

// ==========================================
// Radio: bands, chip init, packet TX/RX, OOK mode switching
// ==========================================

// Current band in MHz; every TX/RX path and the display read it
float bandFreq() {
  return bandFreqs[bandIndex];
}

void initRadio() {

  ELECHOUSE_cc1101.setSpiPin(
    CC1101_SCK,
    CC1101_MISO,
    CC1101_MOSI,
    CC1101_CSN
  );

  ELECHOUSE_cc1101.setGDO0(CC1101_GDO0);

  ELECHOUSE_cc1101.Init();

  radioOK = ELECHOUSE_cc1101.getCC1101();

  if (!radioOK) {
    Serial.println("[ERROR] CC1101 NOT FOUND");
    return;
  }

  Serial.println("[OK] CC1101 READY");
  Serial.print("[OK] VERSION: 0x");
  Serial.println(ELECHOUSE_cc1101.SpiReadStatus(0x31), HEX);

  radioEnterPacketRx();
}

void radioIdle() {

  rawDisarm();

  radioMode = RMODE_OFF;
}

void radioEnterPacketRx() {

  rawDisarm();

  radioMode = RMODE_OFF;

  if (!radioOK) {
    return;
  }

  ELECHOUSE_cc1101.setCCMode(true);
  ELECHOUSE_cc1101.setModulation(0);

  ELECHOUSE_cc1101.setMHZ(bandFreq());
  ELECHOUSE_cc1101.setDRate(RADIO_DRATE);
  ELECHOUSE_cc1101.setRxBW(RADIO_RXBW);
  ELECHOUSE_cc1101.setDeviation(RADIO_DEV);

  ELECHOUSE_cc1101.setSyncMode(2);
  ELECHOUSE_cc1101.setSyncWord(SYNC_HI, SYNC_LO);
  ELECHOUSE_cc1101.setCrc(true);
  ELECHOUSE_cc1101.setPA(RADIO_TX_POWER);

  pinMode(CC1101_GDO0, INPUT);

  ELECHOUSE_cc1101.SetRx();

  radioMode = RMODE_PKT_RX;

  eventLatched = false;
  confirmCounter = 0;
  belowThresholdSince = 0;
}

void radioEnterOokRx() {

  rawDisarm();

  radioMode = RMODE_OFF;

  if (!radioOK) {
    return;
  }

  // false = asynchronous serial (RAW) mode: no packets, GDO0 outputs the demodulated level
  ELECHOUSE_cc1101.setCCMode(false);
  ELECHOUSE_cc1101.setModulation(2);          // 2 = ASK/OOK

  ELECHOUSE_cc1101.setMHZ(bandFreq());
  ELECHOUSE_cc1101.setRxBW(RADIO_RXBW_OOK);

  pinMode(CC1101_GDO0, INPUT);

  ELECHOUSE_cc1101.SetRx();

  delay(2);

  rawArm();

  radioMode = RMODE_OOK_RX;
}

void radioEnterOokTx() {

  rawDisarm();

  radioMode = RMODE_OFF;

  if (!radioOK) {
    return;
  }

  ELECHOUSE_cc1101.setCCMode(false);
  ELECHOUSE_cc1101.setModulation(2);

  ELECHOUSE_cc1101.setMHZ(bandFreq());

  // In RAW mode the library programs MDMCFG3/4 with a symbol rate cap near 5 kBaud,
  // which stretches narrow pulses such as 350 us. Open it to 20 kBaud for replay.
  ELECHOUSE_cc1101.setDRate(20);

  ELECHOUSE_cc1101.setPA(RADIO_TX_POWER);

  // Take GDO0 as an output and drive it low (carrier off) before entering TX:
  // otherwise the pin floats as an input between SetTx and pinMode and spuriously goes high.
  pinMode(CC1101_GDO0, OUTPUT);
  digitalWrite(CC1101_GDO0, LOW);

  ELECHOUSE_cc1101.SetTx();

  // The library's SetTx only issues SIDLE+STX and does not wait for the PLL.
  // IDLE to TX needs roughly 0.7-0.9 ms of calibration, during which the chip ignores
  // input, which swallows the short sync pulse at the head of every frame.
  delay(4);

  radioMode = RMODE_OOK_TX;
}

void pollPackets() {

  if (!radioOK || radioMode != RMODE_PKT_RX) {
    return;
  }

  if (!ELECHOUSE_cc1101.CheckRxFifo(2)) {
    return;
  }

  if (!ELECHOUSE_cc1101.CheckCRC()) {
    Serial.println("[RX] CRC FAIL");
    return;
  }

  int length = ELECHOUSE_cc1101.ReceiveData(rxBuffer);

  if (length <= 0 || length > PKT_MAX) {
    return;
  }

  int rssi = ELECHOUSE_cc1101.getRssi();

  packetsReceived++;

  lastPacketRSSI = rssi;
  lastPacketLength = length;

  for (int i = 0; i < PAYLOAD_KEEP; i++) {
    lastPacketData[i] = i < length ? rxBuffer[i] : 0;
  }

  addCaptureEvent(
    EVENT_PACKET,
    rssi,
    rxBuffer,
    length
  );
}

void updateRadio() {

  if (!radioOK || radioMode != RMODE_PKT_RX) {
    return;
  }

  currentRSSI = ELECHOUSE_cc1101.getRssi();

  currentMARC =
    ELECHOUSE_cc1101.SpiReadStatus(0x35);

  if (currentMARC != 0x0D) {
    return;
  }

  int rssi = currentRSSI;

  if (rssi < RELEASE_THRESHOLD_DBM) {

    confirmCounter = 0;

    if (belowThresholdSince == 0) {
      belowThresholdSince = millis();
    }

    if (
      eventLatched &&
      millis() - belowThresholdSince >= REARM_TIME_MS
    ) {

      eventLatched = false;

      Serial.println("[DETECT] Rearmed");
    }
  }

  else {
    belowThresholdSince = 0;
  }

  if (!eventLatched && rssi >= ENERGY_THRESHOLD_DBM) {

    confirmCounter++;

    if (confirmCounter >= CONFIRM_SAMPLES) {

      addCaptureEvent(EVENT_ENERGY, rssi, NULL, 0);

      eventLatched = true;
      confirmCounter = 0;

      belowThresholdSince = 0;
    }
  }

  else if (rssi < ENERGY_THRESHOLD_DBM) {

    confirmCounter = 0;
  }
}

void transmitTestPacket() {

  if (!radioOK || radioMode != RMODE_PKT_RX) {
    return;
  }

  uint8_t packet[8];

  packet[0] = 'H';
  packet[1] = 'L';
  packet[2] = '3';
  packet[3] = '2';

  packet[4] = (uint8_t)(txCounter & 0xFF);
  packet[5] = (uint8_t)((txCounter >> 8) & 0xFF);

  uint32_t seconds = millis() / 1000UL;

  packet[6] = (uint8_t)(seconds & 0xFF);
  packet[7] = (uint8_t)((seconds >> 8) & 0xFF);

  txCounter++;

  ELECHOUSE_cc1101.SendData(packet, sizeof(packet), 60);

  ELECHOUSE_cc1101.SetRx();

  txCount++;

  lastTxLength = sizeof(packet);

  for (int i = 0; i < PAYLOAD_KEEP; i++) {
    lastTxBytes[i] = packet[i];
  }

  Serial.print("[TX] #");
  Serial.print(txCount);
  Serial.print("  ");
  printHexToSerial(packet, sizeof(packet));
}

// Changing band: writing the FREQ register is not enough. Front-end bandwidth, PA table
// and IF differ per band, so crossing a band needs a fresh Init() followed by
// re-entering the current page's mode; otherwise edges arrive but TX fails, or lock is lost.
void applyBand() {

  saveBand();

  if (!radioOK) {
    return;
  }

  ELECHOUSE_cc1101.Init();

  if (currentPage == OOK_RX_PAGE) {
    radioEnterOokRx();
  } else {
    radioEnterPacketRx();
  }
}

void saveBand() {

  preferences.begin("hl32", false);
  preferences.putUChar("bd", (uint8_t)bandIndex);
}

void loadBand() {

  preferences.begin("hl32", false);

  uint8_t v = preferences.getUChar("bd", 2);

  bandIndex = (v < BAND_COUNT) ? v : 2;
}
