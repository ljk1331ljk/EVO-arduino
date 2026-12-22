// The run functions of one motor on port M3, like in Pybricks.
// Needs an EvolutionX1E V4.0 with RP2354B firmware 1.3 (EmbeddedSpiFirmwareUpdate).
#include <EvoPybricks.h>
using namespace evo;

Hub hub;
Motor motor(M3);

void setup() {
  Serial.begin(115200);
  hub.begin();
  if (!motor.begin()) {
    Serial.println(motor.last_error());
    return;
  }

  Serial.println("Send any key to run the motor");
  while (!Serial.available()) wait(10);

  motor.run_angle(500, 360);                    // one turn at 500 deg/s, then hold
  motor.run_target(500, 0);                     // back to angle 0
  motor.run_time(300, 1000, Stop::BRAKE);       // for one second

  motor.run_angle(300, 720, Stop::HOLD, false); // do not wait for it
  while (!motor.done()) {
    Serial.printf("angle %.0f  speed %.0f\n", motor.angle(), motor.speed());
    wait(100);
  }

  motor.run(200);                               // until the next command
  wait(1000);
  motor.stop();
}

void loop() {}
