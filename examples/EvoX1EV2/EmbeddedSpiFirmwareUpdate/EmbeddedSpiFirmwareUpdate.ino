#include <EvoX1EV2.h>
#include "firmware-image.h"

EvoX1EV2 evo;
void setup() {
  Serial.begin(115200);
  delay(500);
  if (!evo.begin() || !evo.confirmFirmware()) {
    Serial.println("Cannot connect to/confirm current controller firmware."); return;
  }
  if (evo.firmwareVersion() >= EVO_UPDATE_VERSION) {
    Serial.println("This firmware version or a newer one is already installed."); return;
  }
  if (!evo.beginFirmwareUpdate(EVO_UPDATE_SIZE, EVO_UPDATE_CRC)) {
    Serial.println("Controller rejected update start."); return;
  }
  for (uint32_t offset=0; offset<EVO_UPDATE_SIZE; offset+=256) {
    if (!evo.writeFirmwarePage(EVO_UPDATE_IMAGE+offset,256)) {
      evo.abortFirmwareUpdate(); Serial.println("Transfer failed; update aborted."); return;
    }
  }
  if (!evo.commitFirmwareUpdate()) {
    Serial.println("Commit failed; reset the controller and check its version."); return;
  }
  delay(300);
  if (evo.connected() && evo.firmwareVersion()==EVO_UPDATE_VERSION && evo.confirmFirmware()) {
    Serial.println("Update installed and confirmed.");
  } else Serial.println("Trial not confirmed; leave power on for the ROM rollback.");
}
void loop() { delay(1000); }
