#include <EvoX1EV2.h>

EvoX1EV2 board;
void setup() {
  Serial.begin(115200);
  if (!board.begin()) {
    Serial.println("RP2354B did not respond; check initial SWD firmware.");
    while (true) delay(1000);
  }
  // Explicitly accept only the version this sketch was tested with.
  if ((board.firmwareVersion() != 0x00010000 && board.firmwareVersion() != 0x00010001) || !board.confirmFirmware()) {
    while (true) delay(1000);
  }
  board.servoWrite(1, 90);
  // Motor outputs remain stopped. To test, send a duty command such as:
  // board.motorPower(1, 1000);
}
void loop() {
  int32_t counts[6];
  if (board.motorCounts(counts)) Serial.println(counts[0]);
  else board.stopAll();
  delay(50); // Valid SPI commands refresh the motor lease (<500 ms).
}
