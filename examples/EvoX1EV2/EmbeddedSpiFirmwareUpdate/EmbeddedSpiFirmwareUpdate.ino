#include <EvoX1EV2.h>
#include "firmware-image.h"

EvoX1EV2 board;
void setup() {
  Serial.begin(115200);
  delay(500);
  if (!board.begin() || !board.confirmFirmware()) {
    Serial.println("Cannot connect to/confirm current controller firmware."); return;
  }
  if (board.firmwareVersion() >= EVO_UPDATE_VERSION) {
    Serial.println("This firmware version or a newer one is already installed."); return;
  }
  if (!board.beginFirmwareUpdate(EVO_UPDATE_SIZE, EVO_UPDATE_CRC)) {
    Serial.println("Controller rejected update start."); return;
  }
  for (uint32_t offset=0; offset<EVO_UPDATE_SIZE; offset+=256) {
    if (!board.writeFirmwarePage(EVO_UPDATE_IMAGE+offset,256)) {
      board.abortFirmwareUpdate(); Serial.println("Transfer failed; update aborted."); return;
    }
  }
  if (!board.commitFirmwareUpdate()) {
    Serial.println("Commit failed; reset the controller and check its version."); return;
  }
  delay(300);
  if (board.connected() && board.firmwareVersion()==EVO_UPDATE_VERSION && board.confirmFirmware()) {
    Serial.println("Update installed and confirmed.");
  } else Serial.println("Trial not confirmed; leave power on for the ROM rollback.");
}
void loop() { delay(1000); }
