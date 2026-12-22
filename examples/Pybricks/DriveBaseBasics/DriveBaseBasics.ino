// Driving like in Pybricks. The robot moves about 30 cm: give it 1 m of space.
// Needs an EvolutionX1E V4.0 with RP2354B firmware 1.3 (EmbeddedSpiFirmwareUpdate).
#include <EvoPybricks.h>
using namespace evo;

Hub hub;
// The left motor turns counterclockwise to drive forward.
Motor left(M1, Direction::COUNTERCLOCKWISE);
Motor right(M2);
// Wheel diameter and axle track in mm. The last value trims left against right.
DriveBase robot(left, right, 64, 124, 0.0195);

void setup() {
  Serial.begin(115200);
  hub.begin();
  if (!robot.begin()) {
    Serial.println(robot.last_error());
    return;
  }

  // Top speed in mm/s and {acceleration, deceleration} in mm/s^2. Turns follow.
  robot.settings(330, {400, 300});

  Serial.println("Send any key to drive");
  while (!Serial.available()) wait(10);

  robot.straight(250);          // forward 250 mm
  robot.turn(90);               // right 90 degrees
  robot.arc(100, 90);           // a quarter circle to the right
  robot.turn(0, Stop::HOLD, true, true);  // back to heading 0

  robot.drive(100, 45);         // 100 mm/s while turning 45 deg/s
  wait(2000);
  robot.stop();

  Serial.printf("Drove %.0f mm, heading %.1f\n", robot.distance(), robot.angle());
}

void loop() {}
