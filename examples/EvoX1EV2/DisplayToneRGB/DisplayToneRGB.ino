#include <EvoX1EV2.h>

EvoX1EV2 evo;

void setup() {
  if (!evo.begin()) {
    while (true) delay(1000);
  }
  evo.writeLineToDisplay("EvoX1EV2", 0, true, true);
  evo.setRGB(0, 16, 0);
  evo.playTone(NOTE_A4, 200);
}

void loop() {}
