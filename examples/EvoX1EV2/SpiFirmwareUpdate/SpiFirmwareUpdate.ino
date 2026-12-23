#include <EvoX1EV2.h>
#include <LittleFS.h>
// Generate these values with firmware/evox1ev2/tools/pack-image.mjs.
#include "firmware-image.h"

EvoX1EV2 board;
void setup() {
  Serial.begin(115200);
  if (!board.begin() || !board.confirmFirmware()) return;
  if (!LittleFS.begin()) return;
  File image = LittleFS.open("/evox1ev2.bin", "r");
  if (!image || image.size() != EVO_UPDATE_SIZE) return;
  if (!board.beginFirmwareUpdate(EVO_UPDATE_SIZE, EVO_UPDATE_CRC)) return;
  uint8_t page[256];
  while (image.available()) {
    if (image.read(page, sizeof(page)) != sizeof(page) || !board.writeFirmwarePage(page, sizeof(page))) {
      board.abortFirmwareUpdate(); return;
    }
  }
  if (!board.commitFirmwareUpdate()) return;
  delay(300);
  if (board.connected() && board.firmwareVersion() == EVO_UPDATE_VERSION) {
    // Run additional application-specific checks here before accepting.
    board.confirmFirmware();
  }
}
void loop() { delay(1000); }
