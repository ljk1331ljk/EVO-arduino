#include "EvoServo.h"

// The pulse that turns the grey GeekServo to 360 degrees, on every board.
static const int GREY_360_MAX_US = 2516;

EvoServo::EvoServo(EvoX1EV2 &board, ServoChannel channel, ServoType type)
    : EvoServo(channel, type)
{
    _board = &board;
    setPulse(500, type == GeekServo360Grey ? GREY_360_MAX_US : 2500);
}

EvoServo::EvoServo(ServoChannel servoChannel, ServoType servoType)
{
    _servoChannel = static_cast<uint8_t>(servoChannel);
    if (_servoChannel >= SelectedEvoController::SERVO_COUNT)
    {
        _servoChannel = static_cast<uint8_t>(SERVOUNDEFINED);
    }
    switch (servoType)
    {
    case SG90:
        setPulse(300, 1200);
        setRange(0, 180);
        break;
    case GeekServo360Grey:
        setPulse(200, GREY_360_MAX_US * 4096L / 10000); // PCA9685 steps at 100 Hz
        setRange(0, 360);
        break;
    case GeekServo360Orange:
        setPulse(200, 980);
        setRange(0, 360);
        break;
    case GeekServoContinuous:
        setPulse(180, 1040);
        setRange(-100, 100);
        break;
    case Default:
        setPulse(300, 1200);
        setRange(0, 180);
        break;
    }
    // Pulses in microseconds instead of PCA9685 steps.
    if (SelectedEvoController::HAS_MOTOR_CONTROLLER)
        setPulse(500, servoType == GeekServo360Grey ? GREY_360_MAX_US : 2500);
}

void EvoServo::begin()
{
    if (!_board) _board = EvoX1EV2::motorBoard();
    if (_board || SelectedEvoController::HAS_MOTOR_CONTROLLER) return;
    if (_servoChannel == static_cast<uint8_t>(SERVOUNDEFINED))
        return;
    driver.begin();
}
void EvoServo::setPulse(int minPulse, int maxPulse)
{
    _minPulse = minPulse;
    _maxPulse = maxPulse;
}
void EvoServo::setRange(int minRange, int maxRange)
{
    _minRange = minRange;
    _maxRange = maxRange;
}
void EvoServo::write(int position)
{
    if (_board) {
        if (_servoChannel > 3 || _minRange >= _maxRange) return;
        writeMicroseconds(map(constrain(position, _minRange, _maxRange), _minRange, _maxRange, _minPulse, _maxPulse));
        return;
    }
    if (_servoChannel == static_cast<uint8_t>(SERVOUNDEFINED))
        return;
    driver.setPWMFreq(100);
    driver.setPWM(_servoChannel, 0, map(position, _minRange, _maxRange, _minPulse, _maxPulse));
}

bool EvoServo::writeMicroseconds(int microseconds)
{
    if (microseconds < 500 || microseconds > 2700) return false;
    if (_board) {
        return _servoChannel < 4 && _board->servoWriteMicroseconds(_servoChannel + 1, microseconds);
    }
    if (_servoChannel > SERVO8) return false;
    driver.setPWMFreq(100);
    driver.setPWM(_servoChannel, 0, (microseconds * 4096L + 5000) / 10000);
    return true;
}

void EvoServo::detach()
{
    if (_board) {
        if (_servoChannel < 4) _board->servoDetach(_servoChannel + 1);
    } else if (_servoChannel <= SERVO8) {
        driver.setPWM(_servoChannel, 0, 4096); // PCA9685 full-off bit.
    }
}

void EvoServo::setPWM(int on, int off)
{
    if (_board) {
        if (_servoChannel > 3 || on < 0 || on > 4095 || off < on || off > 4096) return;
        if (off == on || off == 4096) {
            detach();
            return;
        }
        _board->servoWriteMicroseconds(_servoChannel + 1, (off - on) * 20000L / 4096);
        return;
    }
    if (_servoChannel == static_cast<uint8_t>(SERVOUNDEFINED))
        return;
    driver.setPWMFreq(100);
    driver.setPWM(_servoChannel, on, off);
}
