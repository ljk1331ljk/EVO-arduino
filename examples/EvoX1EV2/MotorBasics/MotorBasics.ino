// The run functions of one motor on port M3.
// Needs an EvolutionX1E V4.0 with RP2354B firmware 1.3 (EmbeddedSpiFirmwareUpdate).
#include <Evo.h>

Hub hub;
EvoMotor motor(M3, EVOMotor300);

void setup() {
  Serial.begin(115200);
  hub.begin();

  Serial.println("Send any key to run the motor");
  while (!Serial.available()) wait(10);

  if (!motor.run_angle(500, 360)) {             // one turn at 500 deg/s, then hold
    Serial.println(motor.last_error());
    return;
  }
  motor.run_target(500, 0);                     // back to angle 0
  motor.run_time(300, 1000, BRAKE);       // for one second

  motor.run_angle(300, 720, HOLD, false); // do not wait for it
  while (!motor.done()) {
    Serial.printf("angle %.0f  speed %.0f\n", motor.angle(), motor.speed());
    wait(100);
  }

  motor.run_speed(200);                          // until the next command
  wait(1000);
  motor.stop();
}

void loop() {}
