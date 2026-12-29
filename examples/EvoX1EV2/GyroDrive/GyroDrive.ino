// Driving with a gyro. The robot drives a 25 cm
// square: give it 1 m of space. Mount the BNO055 flat with its top up.
// Needs an EvoX1EV2 with RP2354B firmware 1.3 (EmbeddedSpiFirmwareUpdate).
#include <Evo.h>

Hub hub;
EvoMotor left(M1, EVOMotor300, true);
EvoMotor right(M2, EVOMotor300);
EvoMotorPair robot(left, right, 64, 124);
EvoIMU imu(I2C4);

void setup() {
  Serial.begin(115200);
  hub.begin();

  // From here on every move takes its heading from the gyro. The heading is
  // absolute, so the errors of the four turns do not add up.
  if (!robot.use_gyro(imu)) {
    Serial.println(robot.last_error());
    return;
  }
  // Keep the robot still until the gyro is calibrated.
  for (int i = 0; i < 100 && !imu.ready(); ++i) wait(100);

  Serial.println("Send any key to drive");
  while (!Serial.available()) wait(10);
  robot.reset();

  for (int side = 1; side <= 4; ++side) {
    if (!robot.straight(250) || !robot.turn(90)) {
      Serial.println(robot.last_error());
      break;
    }
    Serial.printf("side %d: heading %.1f\n", side, robot.angle());
  }
  robot.stop();
}

void loop() {}
