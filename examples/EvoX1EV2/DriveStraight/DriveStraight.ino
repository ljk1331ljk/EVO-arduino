// Straight S-curve moves on the EvolutionX1E V4.0 (EvoX1EV2).
// Needs RP2354B firmware 1.3: run EmbeddedSpiFirmwareUpdate once first.
// Send f or b in the Serial Monitor (115200 baud) to drive, any other key to stop.
#include <Evo.h>

EvoX1EV2 board;
// The motor type selects its measured profile. Flip a motor so both drive forward.
EvoMotor left(M1, EVOMotor300, true);
EvoMotor right(M2, EVOMotor300);
// Wheel diameter and wheel spacing in mm, left/right trim.
EvoMotorPair robot(left, right, 64, 124, 0.0195);

void setup() {
  Serial.begin(115200);
  if (!board.begin()) {
    Serial.println("RP motor controller unavailable");
    while (true) delay(1000);
  }
  // Top speed in mm/s, {acceleration, deceleration} in mm/s^2.
  robot.settings(330, {400, 300});

  if (!robot.begin()) Serial.println(robot.last_error());
  else Serial.println("Ready: f = 250 mm forward, b = 250 mm back slowly");
}

void loop() {
  if (!Serial.available()) { delay(5); return; }
  char key = Serial.read();
  if (key == '\r' || key == '\n') return;

  bool started = false;
  float start = robot.distance();
  robot.settings(key == 'b' ? 150 : 330, {400, 300});
  if (key == 'f') started = robot.straight(250, BRAKE, false);  // false: do not wait here
  else if (key == 'b') started = robot.straight(-250, BRAKE, false);
  else { robot.stop(); return; }

  while (!robot.done()) {
    if (Serial.available()) {
      key = Serial.read();
      if (key != '\r' && key != '\n') robot.stop();
    }
    delay(5);
  }
  if (!started || *robot.last_error()) Serial.println(robot.last_error());
  Serial.printf("Moved %.1f mm\n", robot.distance() - start);
}
