// Driving with a gyro, like use_gyro() in Pybricks. The robot drives a 25 cm
// square: give it 1 m of space. Mount the BNO055 flat with its top up.
// Needs an EvolutionX1E V4.0 with RP2354B firmware 1.3 (EmbeddedSpiFirmwareUpdate).
#include <EvoPybricks.h>
using namespace evo;

Hub hub;
Motor left(M1, Direction::COUNTERCLOCKWISE);
Motor right(M2);
DriveBase robot(left, right, 64, 124);
IMU imu(I2C4);

void setup() {
  Serial.begin(115200);
  hub.begin();

  // From here on every move takes its heading from the gyro.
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
