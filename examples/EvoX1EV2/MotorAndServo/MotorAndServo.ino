#include <Evo.h>

EvoX1EV2 board;
EvoMotor motor(board, M1, EV3LargeMotor);
EvoServo servo(board, SERVO1, SG90);

void setup() {
  Serial.begin(115200);
  if (!board.begin()) {
    Serial.println("RP motor controller unavailable");
    while (true) delay(1000);
  }
  motor.begin();
  motor.setStopBehaviour(COAST);
  servo.begin();
  Serial.println("f/r: motor forward/reverse for 1 second, c: encoder count");
  Serial.println("n: servo neutral, a: servo 45 degrees, d: detach servo");
}
void loop() {
  switch (Serial.read()) {
    case 'f': motor.runTime(2048, 1000, true); break;
    case 'r': motor.runTime(-2048, 1000, true); break;
    case 'c': Serial.println(motor.getCount()); break;
    case 'n': Serial.println(servo.writeMicroseconds(1500) ? "Neutral pulse set" : "Servo unavailable"); break;
    case 'a': servo.write(45); break;
    case 'd': servo.detach(); break;
  }
  delay(5);
}
