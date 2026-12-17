#include <EvoX1EV2.h>

EvoX1EV2 board;
int32_t counts[6];
uint8_t activePort;
int signedDuty;
uint32_t stopAt, nextSample, nextConnect;
bool online;
bool resetOnConnect = true;
char line[64];
size_t used;
bool discard;

bool due(uint32_t deadline) {
  return int32_t(millis() - deadline) >= 0;
}

void disconnectRP() {
  // Without further valid commands the RP's own 500 ms lease stops the drivers.
  online = false;
  activePort = 0;
  signedDuty = 0;
  nextConnect = millis() + 1500;
}

bool stopMotor() {
  if (!board.stopAll()) {
    disconnectRP();
    return false;
  }
  activePort = 0;
  signedDuty = 0;
  return true;
}

void serviceMotor() {
  if (!online) {
    if (due(nextConnect)) {
      nextConnect = millis() + 1500;
      online = board.begin(resetOnConnect) && board.stopAll() && board.motorCounts(counts);
      resetOnConnect = false;
    }
    return;
  }
  if (activePort && due(stopAt) && !stopMotor()) return;
  if (due(nextSample)) {
    if (!board.motorCounts(counts)) disconnectRP();
    nextSample = millis() + 75;
  }
}

void handleCommand() {
  unsigned long ticket;
  int port, duty;
  char op[8], extra;
  int fields = sscanf(line, "%lu %7s %d %d %c", &ticket, op, &port, &duty, &extra);
  if (fields < 2) return;
  bool ok = online;
  if (!strcmp(op, "run") && fields == 4 && port >= 1 && port <= 6 &&
      duty != 0 && duty >= -100 && duty <= 100) {
    if (ok && stopMotor()) {
      delay(100);
      ok = board.motorPower(port, duty * 4095 / 100);
      if (ok) {
        activePort = port;
        signedDuty = duty;
        stopAt = millis() + 2000;
      } else disconnectRP();
    } else ok = false;
  } else if (!strcmp(op, "stop") && fields == 2) {
    ok = ok && stopMotor();
  } else if (strcmp(op, "status") || fields != 2) {
    Serial.printf("ERR %lu invalid command\n", ticket);
    return;
  }
  if (!ok) {
    Serial.printf("ERR %lu RP SPI offline\n", ticket);
    return;
  }
  Serial.printf("EVO %lu %lu %u %d", ticket, (unsigned long)board.firmwareVersion(),
                unsigned(activePort), signedDuty);
  for (int32_t count : counts) Serial.printf(" %ld", (long)count);
  Serial.println();
}

void setup() {
  Serial.begin(115200);
}

void loop() {
  serviceMotor();
  for (int n = 0; n < 64 && Serial.available(); ++n) {
    char ch = Serial.read();
    if (ch == '\n') {
      line[used] = 0;
      if (!discard) handleCommand();
      used = 0;
      discard = false;
    } else if (ch != '\r') {
      if (used < sizeof(line)-1) line[used++] = ch;
      else discard = true;
    }
  }
  delay(1);
}
