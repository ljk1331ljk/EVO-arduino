// The three buttons and the four lights of the EvoX1EV2. No motors move.
#include <Evo.h>

EvoX1EV2 evo;

void setup() {
  evo.begin();

  // One light at a time, then all of them.
  for (int number = 1; number <= evo.getRGBCount(); ++number) {
    evo.setRGB(number, 0, 0, 20);
    delay(300);
  }
  evo.setRGB(0, 0, 0);

  evo.writeLineToDisplay("Press the center button", 0, true, true);
  evo.waitForBump(Button::CENTER);  // pressed and released
  evo.playTone(NOTE_A4, 100);
  evo.writeLineToDisplay("Hold any button", 0, true, true);
}

void loop() {
  const bool left = evo.getButton(Button::LEFT) == PRESSED;
  const bool center = evo.getButton(Button::CENTER) == PRESSED;
  const bool right = evo.getButton(Button::RIGHT) == PRESSED;
  evo.setRGB(1, left ? 20 : 0, 0, 0);
  evo.setRGB(2, 0, center ? 20 : 0, 0);
  evo.setRGB(3, 0, 0, right ? 20 : 0);
  delay(20);
}
