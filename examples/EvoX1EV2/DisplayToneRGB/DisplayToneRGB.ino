#include <EvoX1EV2.h>

EvoX1EV2 board;

void setup() {
  if (!board.begin()) {
    while (true) delay(1000);
  }
  board.writeLineToDisplay("EvolutionX1E V4.0", 0, true, true);
  board.setRGB(0, 16, 0);
  board.playTone(NOTE_A4, 200);
}

void loop() {}
