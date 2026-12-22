// Follows the edge of a black line. The robot moves until you send a key.
#include <EvoPybricks.h>
using namespace evo;

Hub hub;
Motor left(M1, Direction::COUNTERCLOCKWISE);
Motor right(M2);
DriveBase robot(left, right, 64, 124);
ColorSensor sensor(I2C1);

const float SPEED = 100;  // mm/s
const float GAIN = 1.2;   // deg/s per % of reflection

void setup() {
  Serial.begin(115200);
  hub.begin();
  if (!sensor.begin() || !robot.begin()) {
    Serial.println("Check the color sensor and motors");
    while (true) wait(1000);
  }
  // Readings above the line and above the floor. Measure yours with sensor.light().
  sensor.reflection_range(100, 900);
  Serial.println("Send any key to start and to stop");
  while (!Serial.available()) wait(10);
  Serial.read();
}

void loop() {
  if (Serial.available()) {
    robot.stop();
    while (true) wait(1000);
  }
  robot.drive(SPEED, GAIN * (sensor.reflection() - 50));
  wait(10);
}
