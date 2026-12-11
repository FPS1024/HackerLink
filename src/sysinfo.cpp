#include "../include/app.h"

#include <esp_flash.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

// ==========================================================
// Flash geometry, read once at boot.
//
// The three sizes that matter and are easy to confuse:
//
//   chip   how much flash the chip on the board really has, read from its ID
//          (16 MB on this hardware, whatever the build was configured for)
//   map    how much of it this firmware's partition table actually uses; the
//          rest is simply not reachable until the table is changed
//   slot   one app slot; two of them exist when the table supports OTA, and the
//          size of one is the budget for the image
//
// "used" is the running image. ESP.getSketchSize() is the only way to get it,
// and it walks the image with a full verify, so it is called exactly once here.
// ==========================================================

static uint32_t chipBytes  = 0;
static uint32_t mapBytes   = 0;
static uint32_t imageBytes = 0;
static uint32_t slotBytes  = 0;

static char slotLabel[12] = "";

void sysInfoInit() {

  // ---- chip: ask the flash driver for the detected size ----
  uint32_t detected = 0;

  if (esp_flash_get_size(NULL, &detected) != ESP_OK) {
    detected = ESP.getFlashChipSize();   // chip ID based fallback
  }

  if (detected == 0) {
    detected = ESP.getFlashChipSize();
  }

  chipBytes = detected;

  // ---- map: highest address the partition table reaches ----
  esp_partition_iterator_t it =
    esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL);

  uint32_t end = 0;

  while (it != NULL) {

    const esp_partition_t* p = esp_partition_get(it);

    if (p != NULL) {
      uint32_t stop = p->address + p->size;

      if (stop > end) {
        end = stop;
      }
    }

    it = esp_partition_next(it);
  }

  if (it != NULL) {
    esp_partition_iterator_release(it);
  }

  mapBytes = end;

  // ---- slot and label of the running app partition ----
  const esp_partition_t* running = esp_ota_get_running_partition();

  if (running != NULL) {
    slotBytes = running->size;
    snprintf(slotLabel, sizeof(slotLabel), "%s", running->label);
  }

  // ---- image: expensive, once ----
  unsigned long started = millis();

  imageBytes = ESP.getSketchSize();

  unsigned long took = millis() - started;

  Serial.print("[SYS] flash ");
  Serial.print(chipBytes / 1024UL);
  Serial.print(" KB, table ");
  Serial.print(mapBytes / 1024UL);
  Serial.print(" KB, slot ");
  Serial.print(slotBytes / 1024UL);
  Serial.print(" KB (");
  Serial.print(slotLabel);
  Serial.print("), image ");
  Serial.print(imageBytes / 1024UL);
  Serial.print(" KB, verified in ");
  Serial.print(took);
  Serial.println(" ms");
}

uint32_t sysChipBytes() {
  return chipBytes;
}

uint32_t sysMapBytes() {
  return mapBytes;
}

uint32_t sysImageBytes() {
  return imageBytes;
}

uint32_t sysSlotBytes() {
  return slotBytes;
}

const char* sysSlotLabel() {
  return slotLabel;
}