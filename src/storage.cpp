#include "../include/app.h"

// ==========================================
// Storage: NVS persistence, record add/delete
// ==========================================

void saveCaptureLog() {

  preferences.putBytes(
    "ev4",
    captureLog,
    sizeof(captureLog)
  );

  preferences.putInt("cnt4", captureCount);
  preferences.putUInt("tot4", totalCaptures);
  preferences.putUInt("pkt4", packetsReceived);
}

void loadCaptureLog() {

  preferences.begin("hl32", false);

  size_t storedLength =
    preferences.getBytesLength("ev4");

  if (storedLength == sizeof(captureLog)) {

    preferences.getBytes(
      "ev4",
      captureLog,
      sizeof(captureLog)
    );

    captureCount = preferences.getInt("cnt4", 0);
    totalCaptures = preferences.getUInt("tot4", 0);
    packetsReceived = preferences.getUInt("pkt4", 0);

    captureCount = constrain(
      captureCount, 0, CAPTURE_SIZE
    );

  } else {

    memset(captureLog, 0, sizeof(captureLog));

    captureCount = 0;
    totalCaptures = 0;
    packetsReceived = 0;

    saveCaptureLog();
  }

  selectedCapture = 0;

  Serial.println("[STORAGE] Loaded");
  Serial.print("[STORAGE] Saved records: ");
  Serial.println(captureCount);
}

void addCaptureEvent(
  uint8_t type,
  int rssi,
  const uint8_t* payload,
  int length
) {

  if (captureCount >= CAPTURE_SIZE) {

    for (int i = 1; i < CAPTURE_SIZE; i++) {
      captureLog[i - 1] = captureLog[i];
    }

    captureCount = CAPTURE_SIZE - 1;
  }

  CaptureEvent event;

  event.uptimeSeconds = millis() / 1000UL;
  event.rssi = (int16_t)rssi;
  event.type = type;

  event.length = (uint8_t)(
    length > PAYLOAD_KEEP ? PAYLOAD_KEEP : length
  );

  memset(event.data, 0, PAYLOAD_KEEP);

  if (payload != NULL && event.length > 0) {
    memcpy(event.data, payload, event.length);
  }

  totalCaptures++;

  event.sequence = totalCaptures;

  captureLog[captureCount] = event;

  captureCount++;

  saveCaptureLog();

  Serial.print(
    type == EVENT_PACKET ? "[PACKET] #" : "[ENERGY] #"
  );
  Serial.print(event.sequence);

  Serial.print(" RSSI: ");
  Serial.print(event.rssi);
  Serial.print(" dBm  ");

  if (type == EVENT_PACKET) {
    Serial.print("LEN: ");
    Serial.print(length);
    Serial.print("  DATA: ");
    printHexToSerial(payload, length);
  } else {
    Serial.println();
  }
}

void deleteSelectedCapture() {

  if (captureCount == 0) {
    return;
  }

  Serial.print("[DELETE] Record #");
  Serial.println(captureLog[selectedCapture].sequence);

  for (int i = selectedCapture; i < captureCount - 1; i++) {
    captureLog[i] = captureLog[i + 1];
  }

  captureCount--;

  memset(
    &captureLog[captureCount],
    0,
    sizeof(CaptureEvent)
  );

  if (selectedCapture >= captureCount && captureCount > 0) {
    selectedCapture = captureCount - 1;
  }

  if (captureCount == 0) {
    selectedCapture = 0;
  }

  saveCaptureLog();

  currentPage = CAPTURE_LOG_PAGE;
}

// Delete record #index, shift the rest down and commit to flash right away
void deleteFrame(int index) {

  if (index < 0 || index >= frameCount) {
    return;
  }

  for (int i = index; i < frameCount - 1; i++) {
    frames[i] = frames[i + 1];
  }

  frameCount--;

  if (selectedFrame >= frameCount) {
    selectedFrame = frameCount > 0 ? frameCount - 1 : 0;
  }

  saveBursts();

  Serial.print("[OOK] frame ");
  Serial.print(index + 1);
  Serial.print(" deleted, left: ");
  Serial.println(frameCount);
}

void saveBursts() {

  preferences.begin("hl32", false);

  preferences.putUChar("dn", (uint8_t)frameCount);

  // header layout: count(2) repeats(2) label(1) band(1) + edges
  static uint8_t blob[6 + MAX_EDGES * 2];

  for (int i = 0; i < frameCount; i++) {

    uint16_t count = frames[i].count;

    if (count > MAX_EDGES) {
      count = MAX_EDGES;
    }

    blob[0] = (uint8_t)(count & 0xFF);
    blob[1] = (uint8_t)(count >> 8);
    blob[2] = (uint8_t)(frames[i].repeats & 0xFF);
    blob[3] = (uint8_t)(frames[i].repeats >> 8);
    blob[4] = frames[i].label;
    blob[5] = frames[i].band;

    memcpy((void*)&blob[6], (const void*)frames[i].edges, count * 2);

    char key[3] = { 'd', (char)('0' + i), 0 };

    preferences.putBytes(key, blob, 6 + count * 2);
  }

  for (int i = frameCount; i < MAX_FRAMES; i++) {

    char key[3] = { 'd', (char)('0' + i), 0 };

    preferences.remove(key);
  }

  // drop the old V1.9 / V1.8 keys (different header size, they must not be mixed)
  preferences.remove("cn");
  preferences.remove("bn");

  for (int i = 0; i < MAX_FRAMES; i++) {

    char cKey[3] = { 'c', (char)('0' + i), 0 };
    char bKey[3] = { 'b', (char)('0' + i), 0 };

    preferences.remove(cKey);
    preferences.remove(bKey);
  }

  Serial.print("[NVS] bursts saved: ");
  Serial.println(frameCount);
}

void loadBursts() {

  preferences.begin("hl32", false);

  static uint8_t blob[6 + MAX_EDGES * 2];
  static uint16_t tmpEdges[MAX_EDGES];

  // legacy migration: always pad to the 6-byte header (count/repeats/label/band)
  // V1.8 and older: bn + b0..b7, 4-byte header (no label, no band)
  // V1.9: cn + c0..c7, 5-byte header (label, no band)
  // edge data is moved as is, so existing remotes need no re-recording.
  if (!preferences.isKey("dn")) {

    bool fromC = preferences.isKey("cn");

    const char* countKey = fromC ? "cn" : "bn";
    size_t oldHead = fromC ? 5 : 4;

    if (preferences.isKey(countKey)) {

      uint8_t oldN = preferences.getUChar(countKey, 0);

      if (oldN > MAX_FRAMES) {
        oldN = MAX_FRAMES;
      }

      for (int i = 0; i < oldN; i++) {

        char oldKey[3] = { fromC ? 'c' : 'b', (char)('0' + i), 0 };
        char newKey[3] = { 'd', (char)('0' + i), 0 };

        size_t len = preferences.getBytesLength(oldKey);

        if (len < oldHead + 2 || len > sizeof(blob) - 2) {
          continue;
        }

        if (preferences.getBytes(oldKey, blob, len) != len) {
          continue;
        }

        // shift all edges to offset 6
        memmove((void*)&blob[6], (const void*)&blob[oldHead], len - oldHead);

        if (!fromC) {
          blob[4] = 0;        // V1.8 had no label
        }

        // old records do not know their band, fill in the currently selected one
        blob[5] = (uint8_t)bandIndex;

        preferences.putBytes(newKey, blob, len + (6 - oldHead));
      }

      preferences.putUChar("dn", oldN);

      Serial.println("[NVS] migrated old frames");
    }
  }

  uint8_t n = preferences.getUChar("dn", 0);

  if (n > MAX_FRAMES) {
    n = MAX_FRAMES;
  }

  frameCount = 0;
  selectedFrame = 0;

  for (int i = 0; i < n; i++) {

    char key[3] = { 'd', (char)('0' + i), 0 };

    size_t len = preferences.getBytesLength(key);

    if (len < 8 || len > sizeof(blob)) {
      continue;
    }

    if (preferences.getBytes(key, blob, len) != len) {
      continue;
    }

    uint16_t count = (uint16_t)blob[0] | ((uint16_t)blob[1] << 8);

    if (count < 8 || count > MAX_EDGES) {
      continue;
    }

    if (6 + (size_t)count * 2 > len) {
      continue;
    }

    memcpy((void*)&tmpEdges, (const void*)&blob[6], count * 2);

    storeFrame(frameCount, tmpEdges, count);

    frames[frameCount].repeats =
      (uint16_t)blob[2] | ((uint16_t)blob[3] << 8);

    frames[frameCount].label =
      (blob[4] < LABEL_COUNT) ? blob[4] : 0;

    frames[frameCount].band =
      (blob[5] < BAND_COUNT) ? blob[5] : 2;

    frameCount++;
  }

  if (frameCount > 0) {
    selectedFrame = frameCount - 1;
  }

  Serial.print("[NVS] bursts loaded: ");
  Serial.println(frameCount);
}

void saveTxSettings() {

  preferences.begin("hl32", false);

  preferences.putUChar("rt", replayTimes);
  preferences.putUShort("rg", replayGapMs);
  preferences.putBool("ab", autoScan);
}

void loadTxSettings() {

  preferences.begin("hl32", false);

  replayTimes = preferences.getUChar("rt", 3);
  replayGapMs = preferences.getUShort("rg", 20);
  autoScan = preferences.getBool("ab", true);

  if (replayTimes < 1)  replayTimes = 1;
  if (replayTimes > 10) replayTimes = 10;

  if (replayGapMs < 5)  replayGapMs = 5;
  if (replayGapMs > 60) replayGapMs = 60;
}
