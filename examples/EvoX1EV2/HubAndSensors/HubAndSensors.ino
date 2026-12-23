// Hub, sensors and timing. No motors move.
#include <Evo.h>

Hub hub;  // the board chosen by the build flag
ColorSensor color(I2C1);
DistanceSensor eyes(I2C3);
IMU imu(I2C4);
StopWatch watch;

void setup() {
  Serial.begin(115200);
  hub.begin();
  hub.speaker.play_notes({"C4/8", "E4/8", "G4/4"});
  hub.light.blink(Color::GREEN * 0.2, {500, 500});
  hub.screen.print("Hello!");

  color.detectable_colors({Color::RED, Color::YELLOW, Color::GREEN, Color::BLUE, Color::WHITE, Color::NONE});
  if (!color.begin()) Serial.println("No color sensor on I2C1");
  if (!eyes.begin()) Serial.println("No distance sensor on I2C3");
  if (!imu.begin()) Serial.println("No IMU on I2C4");
}

void loop() {
  Serial.printf("%6lu ms  battery %d mV", (unsigned long)watch.time(), hub.battery.voltage());
  if (color.begin()) {
    Color hsv = color.hsv();
    Serial.printf("  %s h=%.0f s=%.0f v=%.0f  reflection %d%%", color.color().name(), hsv.h, hsv.s, hsv.v, color.reflection());
  }
  if (hub.buttons.pressed(Button::CENTER)) Serial.print("  center button");
  if (eyes.begin()) Serial.printf("  %d mm", eyes.distance());
  if (imu.begin()) Serial.printf("  heading %.1f", imu.heading());
  Serial.println();
  wait(500);
}
