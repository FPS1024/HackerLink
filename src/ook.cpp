#include "../include/app.h"

// ==========================================
// OOK raw waveform: edge capture, whole-burst recording, verbatim replay, auto scan
// ==========================================

// Only the time between consecutive edges is stored, polarity is not evaluated:
// under OOK the level always alternates, so replay simply starts at HIGH (carrier on).
void IRAM_ATTR rawEdgeIsr() {

  if (!rawArmed) {
    return;
  }

  uint32_t now = micros();

  lastEdgeMs = millis();

  if (!rawHaveEdge) {
    rawHaveEdge = true;
    rawLastUs = now;
    return;
  }

  uint32_t delta = now - rawLastUs;

  rawLastUs = now;

  if (delta > 0xFFFFUL) {
    delta = 0xFFFFUL;
  }

  ringBuf[ringHead] = (uint16_t)delta;

  ringHead++;

  if (ringHead >= RAW_RING) {
    ringHead = 0;
  }

  ringEdges++;
}

void rawArm() {

  rawHaveEdge = false;
  ringHead = 0;
  ringEdges = 0;

  armCount++;
  edgesAtLastStore = 0;

  attachInterrupt(
    digitalPinToInterrupt(CC1101_GDO0),
    rawEdgeIsr,
    CHANGE
  );

  rawArmed = true;
}

void rawDisarm() {

  if (rawArmed) {

    rawArmed = false;

    detachInterrupt(
      digitalPinToInterrupt(CC1101_GDO0)
    );
  }
}

void storeFrame(
  int slot,
  const uint16_t* edges,
  uint16_t count
) {

  if (slot < 0 || slot >= MAX_FRAMES) {
    return;
  }

  if (count > MAX_EDGES) {
    count = MAX_EDGES;
  }

  frames[slot].count = count;
  frames[slot].period = count;
  frames[slot].repeats = 1;
  frames[slot].label = 0;
  frames[slot].band = (bandIndex < BAND_COUNT) ? (uint8_t)bandIndex : 2;

  for (uint16_t i = 0; i < count; i++) {
    frames[slot].edges[i] = edges[i];
  }
}

// Same remote or not:
// a long press and a short press differ a lot in edge count (2 frames vs 5),
// so only the common prefix is compared, equal length is not required.
bool frameMatches(
  const RawFrame& frame,
  const uint16_t* candidate,
  uint16_t count
) {

  if (frame.count < 8 || count < 8) {
    return false;
  }

  uint16_t limit = frame.count < count ? frame.count : count;

  uint16_t good = 0;

  for (uint16_t i = 0; i < limit; i++) {

    uint16_t a = frame.edges[i];
    uint16_t b = candidate[i];

    uint16_t lo = a < b ? a : b;
    uint16_t hi = a < b ? b : a;

    // one pulse may deviate by 30 % plus 60 us absolute tolerance
    if (hi <= lo + (lo / 3) + 60) {
      good++;
    }
  }

  return good * 10 >= (uint32_t)limit * 9;
}

// Whole-burst capture: all edges of one key press (including auto-repeat while
// held), from the end of the previous silence to the start of the next one.
//
// No guessing of frame length or sync position. On a real waveform the CC1101
// has AGC wobble while the carrier ramps up and the release silence merges into
// the last low, so a guessed frame start is off by one. Such a frame still
// self-matches but decodes to all zero and is ignored. Verbatim copy assumes nothing.
void scanRawBuffer() {

  static uint16_t snap[RAW_RING];
  static uint32_t lastScanEdges = 0;

  uint32_t total;
  uint16_t head;

  noInterrupts();
  total = ringEdges;
  head = ringHead;
  interrupts();

  if (total < 8) {
    return;
  }

  if (total < lastScanEdges) {
    lastScanEdges = 0;
  }

  if (total - lastScanEdges < 8) {
    return;
  }

  lastScanEdges = total;

  int n = (total < RAW_RING) ? (int)total : RAW_RING;

  int startIdx = ((int)head - n + RAW_RING * 2) % RAW_RING;

  noInterrupts();

  int firstChunk = n;

  if (startIdx + firstChunk > RAW_RING) {
    firstChunk = RAW_RING - startIdx;
  }

  memcpy((void*)snap, (const void*)&ringBuf[startIdx], firstChunk * 2);

  if (n > firstChunk) {
    memcpy(
      (void*)&snap[firstChunk],
      (const void*)ringBuf,
      (n - firstChunk) * 2
    );
  }

  interrupts();

  // the two most recent silences bracket the press that just happened
  int lastGap = -1;
  int prevGap = -1;

  for (int i = n - 1; i >= 0; i--) {

    if (snap[i] < BURST_GAP_US) {
      continue;
    }

    if (lastGap < 0) {
      lastGap = i;
    } else {
      prevGap = i;
      break;
    }
  }

  if (lastGap < 0) {
    return;                 // burst not finished yet, wait for release
  }

  int bstart = prevGap + 1;
  int bcount = lastGap - bstart;

  if (bcount < 8 || bcount > MAX_EDGES) {
    return;
  }

  // a burst must start with a short pulse (carrier just switched on), otherwise the ring buffer cut it
  if (snap[bstart] >= SYNC_MIN_US) {
    return;
  }

  // a burst needs at least one sync-length low, otherwise it is noise
  bool hasSync = false;

  for (int i = bstart; i < lastGap; i++) {

    if (snap[i] >= SYNC_MIN_US) {
      hasSync = true;
      break;
    }
  }

  if (!hasSync) {
    return;
  }

  totalRawFrames++;

  edgesAtLastStore = ringEdges;

  // Real signal found: hold this band for a few seconds so the receiver does not
  // wander off while the user is still pressing (also avoids records at different bands)
  bandLockUntil = millis() + BAND_LOCK_MS;

  // Monitor-only entry (Sub-GHz > Signal Monitor): the burst is real, the band
  // is locked, but it never lands in a record slot.
  if (!captureEnabled) {
    return;
  }

  int match = -1;

  for (int i = 0; i < frameCount; i++) {

    if (frameMatches(frames[i], &snap[bstart], (uint16_t)bcount)) {
      match = i;
      break;
    }
  }

  if (match >= 0) {

    frames[match].repeats++;

    if (frames[match].repeats > 60000) {
      frames[match].repeats = 60000;
    }

    return;
  }

  if (frameCount < MAX_FRAMES) {

    storeFrame(frameCount, &snap[bstart], (uint16_t)bcount);
    frameCount++;
    selectedFrame = frameCount - 1;

  } else {

    for (int i = 1; i < MAX_FRAMES; i++) {
      frames[i - 1] = frames[i];
    }

    storeFrame(MAX_FRAMES - 1, &snap[bstart], (uint16_t)bcount);
    selectedFrame = MAX_FRAMES - 1;
  }

  saveBursts();

  Serial.print("[OOK] burst #");
  Serial.print(frameCount);
  Serial.print("  edges: ");
  Serial.print(bcount);
  Serial.print("  head: ");

  for (int i = 0; i < 8 && i < bcount; i++) {
    Serial.print(snap[bstart + i]);
    Serial.print(' ');
  }

  Serial.println();
}

// Find the sync header of the first frame in the burst and decode it for verification.
// after the sync low each pair of edges is one bit: [high][low], short low = 0, long low = 1.
bool decodeFrameGuess(
  const RawFrame& frame,
  uint32_t& code,
  int& bits
) {

  code = 0;
  bits = 0;

  if (frame.count < 10) {
    return false;
  }

  // find the sync header: first "short high + long low" pair
  int sync = -1;

  for (uint16_t i = 1; i + 1 < frame.count; i++) {

    if (frame.edges[i] >= SYNC_MIN_US &&
        frame.edges[i - 1] < SYNC_MIN_US) {
      sync = i;
      break;
    }
  }

  if (sync < 0) {
    return false;
  }

  uint16_t vmin = 0xFFFF;
  uint16_t vmax = 0;
  int reps = 0;

  // data lows sit at sync+2, sync+4, ... stop at the next long low (sync of the next frame)
  for (uint16_t i = sync + 2; i < frame.count; i += 2) {

    if (frame.edges[i] >= SYNC_MIN_US) {
      break;
    }

    if (frame.edges[i] < vmin) vmin = frame.edges[i];
    if (frame.edges[i] > vmax) vmax = frame.edges[i];
    reps++;
  }

  if (reps < 4) {
    return false;
  }

  // short and long must really separate here, otherwise the start is wrong: do not force it
  if ((uint32_t)vmax < (uint32_t)vmin * 3 / 2) {
    return false;
  }

  uint16_t threshold = (vmin + vmax) / 2;

  uint32_t acc = 0;
  int n = 0;

  for (uint16_t i = sync + 2; i < frame.count; i += 2) {

    if (frame.edges[i] >= SYNC_MIN_US) {
      break;
    }

    if (n >= 24) {
      break;
    }

    acc = (acc << 1) | (frame.edges[i] > threshold ? 1UL : 0UL);
    n++;
  }

  code = acc;
  bits = n;

  return true;
}

void replayFrame(int index) {

  if (!radioOK) {
    return;
  }

  if (index < 0 || index >= frameCount) {
    return;
  }

  RawFrame snapshot;

  memcpy(&snapshot, &frames[index], sizeof(RawFrame));

  // Too few edges means this is a noise fragment and replaying it does nothing.
  // Saying it here avoids blaming the transmitter.
  if (snapshot.count < 8) {

    display.clearBuffer();
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(3, 9, "REPLAY ABORT");
    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(3, 26, "FRAME TOO SHORT:");
    display.setCursor(3, 38);
    display.print(snapshot.count);
    display.print(" edges, need >= 8");
    display.drawStr(3, 52, "RE-CAPTURE IT");
    display.sendBuffer();

    delay(1500);
    return;
  }

  // Replay a record on the band it was captured on.
  // Crossing bands needs a full Init() (front end and PA table follow the band), writing FREQ alone loses lock.
  if (snapshot.band < BAND_COUNT && snapshot.band != bandIndex) {

    bandIndex = snapshot.band;

    saveBand();

    ELECHOUSE_cc1101.Init();

    Serial.print("[OOK TX] band switch to ");
    Serial.println(bandNames[bandIndex]);
  }

  // explicit feedback: pressing OK shows this page first
  display.clearBuffer();
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(3, 9, "REPLAYING");
  display.setFont(u8g2_font_5x7_tf);
  display.setCursor(3, 25);
  if (snapshot.label > 0) {

    display.print(labelNames[snapshot.label]);

  } else {

    display.print("ID ");
    display.print(index + 1);
  }

  display.print("  ");
  display.print(snapshot.count);
  display.print(" edges");
  display.setCursor(3, 36);
  display.print("x");
  display.print(replayTimes);
  display.print("  gap ");
  display.print(replayGapMs);
  display.print("ms");
  display.drawStr(3, 50, "TX ON ");
  display.setCursor(33, 50);
  display.print(bandFreq(), 2);
  display.print("MHz");
  display.drawStr(3, 62, "PLEASE WAIT...");
  display.sendBuffer();

  Serial.print("[OOK TX] frame ");
  Serial.print(index + 1);
  Serial.print("  edges: ");
  Serial.print(snapshot.count);
  Serial.print("  x");
  Serial.println(replayTimes);

  radioEnterOokTx();

  for (uint8_t rep = 0; rep < replayTimes; rep++) {

    // gap between frames: low level = carrier off. It must exceed the sync header (10.5 ms)
    // so the receiver treats it as "frame end, next frame start".
    digitalWrite(CC1101_GDO0, LOW);
    delay(replayGapMs);

    // edges[0] is the short high of the sync header, so start at HIGH (carrier on)
    bool level = true;

    for (uint16_t i = 0; i < snapshot.count; i++) {

      digitalWrite(CC1101_GDO0, level ? HIGH : LOW);
      delayMicroseconds(snapshot.edges[i]);

      level = !level;
    }

    digitalWrite(CC1101_GDO0, LOW);
  }

  radioEnterOokRx();

  // no capture while the list page is open, so indices stay stable while browsing
  rawDisarm();

  Serial.println("[OOK TX] done");
}

// Hop to the next band after a quiet period, until something is heard.
// Hop only after a burst is fully stored (>35 ms silence) plus another 250 ms of quiet,
// so a frame head is never cut off.
// Noise watchdog: the ring buffer holds only 512 entries. If a band is permanently
// jammed the real press is pushed out before a burst completes and 35 ms of silence never come.
// When many edges pile up without a single stored burst, start over.
void guardNoise() {

  if (!radioOK || radioMode != RMODE_OOK_RX || !rawArmed) {
    return;
  }

  if (ringEdges - edgesAtLastStore < NOISE_EDGE_LIMIT) {
    return;
  }

  noiseResets++;
  lastNoiseMs = millis();

  Serial.print("[OOK] noise reset, edges: ");
  Serial.println(ringEdges);

  rawDisarm();
  rawArm();
}

void updateAutoScan() {

  if (!autoScan || !radioOK) {
    return;
  }

  // Both live screens hop; the standalone Signal Monitor page counts edges too
  bool live = (currentPage == OOK_RX_PAGE || currentPage == MONITOR_PAGE);

  if (!live || radioMode != RMODE_OOK_RX) {
    return;
  }

  unsigned long now = millis();

  if (now < bandLockUntil) {
    return;
  }

  if (now - lastEdgeMs < AUTO_QUIET_MS) {
    return;
  }

  if (now - lastHopMs < AUTO_HOP_MS) {
    return;
  }

  lastHopMs = now;

  bandIndex++;

  if (bandIndex >= BAND_COUNT) {
    bandIndex = 0;
  }

  scanRawBuffer();          // safety: store a burst finished on the old band first
  radioEnterOokRx();        // re-enter OOK receive on the new band
}
