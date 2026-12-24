#include "EvoMotor.h"
#include "../robotics/EvoMotion.h"

EvoMotor::EvoMotor(EvoX1EV2 &board, MotorPort port, MotorType type, bool flip)
    : EvoMotor(port, type, flip)
{
    _board = &board;
}

namespace
{
uint8_t motorPortIndex(MotorPort motorPort)
{
    switch (motorPort)
    {
    case M1: return 0;
    case M2: return 1;
    case M3: return 2;
    case M4: return 3;
    }
    return 0;
}

template <typename Board>
void enableMotorDriver()
{
    if constexpr (Board::HAS_NSLEEP_PIN)
        Board::enableMotorDriver();
}
}

EvoMotor::EvoMotor(MotorPort motorPort, MotorType motorType, bool motorFlip, float gearRatio)
{
    _gear = gearRatio > 0 ? gearRatio : 1;
    _motorType = motorType;
    switch (motorType)
    {
    case GENERICWITHENCODER:
        setParameters(motorPort, !motorFlip, 4000, 100, 150, 700, true, 360);
        break;
    case GENERICWITHOUTENCODER:
        setParameters(motorPort, !motorFlip, 4000, 100, 0, 0, false);
        break;
    case EV3LargeMotor:
        setParameters(motorPort, !motorFlip, 4000, 100, 150, 700, true, 720);
        break;
    case EV3MediumMotor:
        setParameters(motorPort, motorFlip, 4000, 150, 150, 700, true, 720);
        break;
    case GeekServoDCMotor:
        setParameters(motorPort, motorFlip, 4000, 100, 0, 0, false);
        break;
    case ITERMK495:
        setParameters(motorPort, !motorFlip, 4000, 500, 10, 50, true, 1204);
        break;
    case ITERMK330:
        setParameters(motorPort, !motorFlip, 4000, 500, 10, 50, true, 1807);
        break;
    case ITERMK195:
        setParameters(motorPort, !motorFlip, 4000, 100, 10, 50, true, 2988);
        break;
    case EVOMotor300:
        setParameters(motorPort, !motorFlip, 4000, 100, 150, 700, true, 2800);
        break;
    case EVOMotor100:
        setParameters(motorPort, !motorFlip, 4000, 100, 150, 700, true, 8400);
        break;
    case EVOMotor200: // turns the other way than EVOMotor300 and EVOMotor100
        setParameters(motorPort, motorFlip, 4000, 100, 150, 700, true, 4213);
        break;
    }

    int offset = static_cast<int>(motorPort) - static_cast<int>(M1);
    _remotePort = offset >= 0 && offset <= 10 && offset % 2 == 0 ? offset / 2 + 1 : 0;
    _remoteEncoderFlip = _motorFlip;

    const MotorPinDefinition pins =
        SelectedEvoController::motorPins(motorPortIndex(_motorPort));

    if (_motorFlip)
    {
        _motorPins = {pins.power2, pins.power1, pins.encoder2, pins.encoder1};
    }
    else
    {
        _motorPins = {pins.power1, pins.power2, pins.encoder1, pins.encoder2};
    }
}

void EvoMotor::setParameters(MotorPort motorPort, bool motorFlip, int maxSpd, int minSpd, float kp, float kd, bool encoderAvailable, int countPerRevolution)
{
    _motorFlip = motorFlip;
    _motorPort = motorPort;
    _maxSpd = maxSpd;
    _minSpd = minSpd;
    _countPerRevolution = countPerRevolution;
    _encoderAvailable = encoderAvailable;
    _kp = kp;
    _kd = kd;
}

bool EvoMotor::begin()
{
    if (motorTaskHandle) return true;
    if (!_board) _board = EvoX1EV2::motorBoard();
    if (_board) {
        if (_remotePort < 1 || _remotePort > 6 || !_board->connected()) return false;
        resetCount();
    } else {
        // Ports M5 and M6, and boards whose motors hang on a motor controller, need that controller.
        if (_remotePort < 1 || _remotePort > 4 || SelectedEvoController::HAS_MOTOR_CONTROLLER) return false;
        enableMotorDriver<SelectedEvoController>();
        driver.begin();
        encoder.attachFullQuad(_motorPins.tach1, _motorPins.tach2);
        encoder.clearCount();
    }

    xTaskCreate(motorControlTask, "Motor Control Task", _board ? 4096 : 2048, this, 1, &motorTaskHandle);
    xTaskCreate(motorSpeedTask, "Motor Speed Task", _board ? 3072 : 1024, this, 1, NULL);

    coast();
    return true;
}

void EvoMotor::flipEncoderDirection(bool flip)
{
    if (_board) { _remoteEncoderFlip = _motorFlip != flip; resetCount(); return; }
    if (flip)
    {
        encoder.detach();
        encoder.attachFullQuad(_motorPins.tach2, _motorPins.tach1);
        encoder.clearCount();
    }
    else
    {
        encoder.detach();
        encoder.attachFullQuad(_motorPins.tach1, _motorPins.tach2);
        encoder.clearCount();
    }
}

void EvoMotor::setSpeedLimit(int maxSpd, int minSpd)
{
    _maxSpd = maxSpd;
    _minSpd = minSpd;
}

void EvoMotor::getSpeedLimit(int *maxSpd, int *minSpd)
{
    *maxSpd = _maxSpd;
    *minSpd = _minSpd;
}

void EvoMotor::setEncoderAvailable(bool encoderAvailable)
{
    _encoderAvailable = encoderAvailable;
}

// Method to get encoder availability
bool EvoMotor::isEncoderAvailable()
{
    return _encoderAvailable;
}

// Method to set encoder count per revolution
void EvoMotor::setCountPerRevolution(int countPerRevolution)
{
    _countPerRevolution = countPerRevolution;
}

// Method to get encoder count per revolution
int EvoMotor::getCountPerRevolution()
{
    return _countPerRevolution;
}

// Method to get the encoder count
int EvoMotor::getCount()
{
    if (_board) {
        int32_t values[6];
        if (_board->motorCounts(values) && _remotePort >= 1 && _remotePort <= 6) {
            uint32_t raw = static_cast<uint32_t>(values[_remotePort - 1]);
            if (_remoteEncoderFlip) raw = 0u - raw;
            _remoteLastCount = static_cast<int32_t>(raw + static_cast<uint32_t>(_remoteOffset));
        } else _board->stopAll();
        return _remoteLastCount;
    }
    return encoder.getCount();
}

// Method to set the encoder count
void EvoMotor::setCount(int count)
{
    if (_board) {
        int32_t values[6];
        if (_remotePort == 0 || !_board->motorCounts(values)) return;
        uint32_t raw = static_cast<uint32_t>(values[_remotePort - 1]);
        if (_remoteEncoderFlip) raw = 0u - raw;
        _remoteOffset = static_cast<int32_t>(static_cast<uint32_t>(count) - raw);
        _remoteLastCount = count;
        return;
    }
    encoder.setCount(count);
}

// Method to reset the encoder count
void EvoMotor::resetCount()
{
    setCount(0);
}

// Method to get current angle
int EvoMotor::getAngle()
{
    return _countPerRevolution > 0 ? static_cast<int>(static_cast<int64_t>(getCount()) * 360 / _countPerRevolution) : 0;
}

// Method to reset angle
void EvoMotor::resetAngle()
{
    resetCount();
}

// Method to set angle
void EvoMotor::setAngle(int angle)
{
    setCount(static_cast<int>(static_cast<int64_t>(angle) * _countPerRevolution / 360));
}

// Method returns if the motor is stalled
bool EvoMotor::isStalled()
{
    return abs(this->getSpeed()) < this->_stallThreshold;
}

// Method to set the motor stall thersholds
void EvoMotor::setStallThreshold(int threshold)
{
    _stallThreshold = threshold;
}

// Method to stop the motor
void EvoMotor::setStopBehaviour(MotorStop motorStopState)
{
    _motorStopBehaviour = motorStopState;
}

// Method to stop the motor using motorStopState
void EvoMotor::stop()
{
    switch (_motorStopBehaviour)
    {
    case BRAKE:
        brake();
        break;
    case COAST:
        coast();
        break;
    case HOLD:
        hold();
        break;
    default:
        brake();
    }
}

// Method to stop the motor
void EvoMotor::coast()
{
    if (haltControlled(COAST)) return;
    this->pauseMotorTask();
    this->move(0);
}

// Method to brake the motor
void EvoMotor::brake()
{
    if (haltControlled(BRAKE)) return;
    this->pauseMotorTask();
    if (_board) { EvoMotionEngine::release(_board, _remotePort); _board->motorBrake(_remotePort); return; }
    if (_motorPort == M5 || _motorPort == M6) return;
    driver.setPWM(_motorPins.power1, 4096, 0);
    driver.setPWM(_motorPins.power2, 4096, 0);
}

void EvoMotor::hold()
{
    if (haltControlled(HOLD)) return;
    this->_targetValue = this->getAngle();
    this->_targetSpeed = this->_holdPower;
    this->_runMode = runMode::HOLDPOS;
    this->resumeMotorTask();
}
void EvoMotor::setHoldPower(uint16_t power)
{
    this->_holdPower = power;
}

void EvoMotor::move(int speed)
{
    speed = constrain(speed, -4095, 4095);
    if (_board) { EvoMotionEngine::release(_board, _remotePort); if (!_board->motorPower(_remotePort, _motorFlip ? -speed : speed)) _board->stopAll(); return; }
    if (_motorPort == M5 || _motorPort == M6) return;
    driver.setPWMFreq(2500);
    if (speed > 0)
    {
        driver.setPWM(_motorPins.power1, 0, speed);
        driver.setPWM(_motorPins.power2, 0, 0);
    }
    else if (speed < 0)
    {
        driver.setPWM(_motorPins.power1, 0, 0);
        driver.setPWM(_motorPins.power2, 0, -speed);
    }
    else
    {
        driver.setPWM(_motorPins.power1, 0, 0);
        driver.setPWM(_motorPins.power2, 0, 0);
    }
}

void EvoMotor::run(int speed)
{
    this->pauseMotorTask();
    this->move(speed);
}

void EvoMotor::runCount(int speed, int count, bool blocking)
{
    if (blocking)
    {
        this->pauseMotorTask();
        this->resetCount();
        this->move(speed);
        while (abs(this->getCount()) < abs(count))
            vTaskDelay(1);
        this->stop();
    }
    else
    {
        this->_targetValue = count;
        this->_targetSpeed = speed;
        this->_runMode = runMode::COUNT;
        this->resumeMotorTask();
    }
}

// Method to run the motor for a specified number of degrees
void EvoMotor::runAngle(int speed, int angle, bool blocking)
{
    if (blocking)
    {
        this->pauseMotorTask();
        this->resetAngle();
        this->move(speed);
        while (abs(this->getAngle()) < abs(angle))
            vTaskDelay(1);
        this->stop();
    }
    else
    {
        this->_targetValue = angle;
        this->_targetSpeed = speed;
        this->_runMode = runMode::ANGLE;
        this->resumeMotorTask();
    }
}

void EvoMotor::runTime(int speed, int timeMS, bool blocking)
{
    if (blocking)
    {
        this->pauseMotorTask();
        this->move(speed);
        vTaskDelay(timeMS / portTICK_PERIOD_MS);
        this->stop();
    }
    else
    {
        this->_targetValue = timeMS;
        this->_targetSpeed = speed;
        this->_runMode = runMode::TIME;
        this->resumeMotorTask();
    }
}

void EvoMotor::runTarget(int speed, int angle, MotorStop then, bool blocking)
{
    if (blocking)
    {
        int count = 0;
        int _error = 0, _previousError = 0;
        int _motorSpeed;
        while (true)
        {
            _error = angle - this->getAngle();
            _motorSpeed = _error * _kp + (_error - _previousError) * _kd;
            _motorSpeed = constrain(_motorSpeed, 0 - speed, speed);
            this->move(_motorSpeed);
            _previousError = _error;
            if (abs(this->getAngle() - angle) < 3)
            {

                count++;
                if (count > 10)
                    break;
            }
            else
            {
                count = 0;
            }
            vTaskDelay(1);
        }
        switch (then)
        {
        case BRAKE:
            this->brake();
            break;
        case COAST:
            this->coast();
            break;
        case HOLD:
            this->hold();
            break;
        default:
            break;
        }
    }
    else
    {
        this->_targetSpeed = speed;
        this->_targetValue = angle;
        this->_targetThen = then;
        this->_runMode = runMode::TARGET;
        this->resumeMotorTask();
    }
}

void EvoMotor::setTargetPD(float kp, float kd)
{
    _kp = kp;
    _kd = kd;
}

void EvoMotor::getTargetPD(float *kp, float *kd)
{
    *kp = _kp;
    *kd = _kd;
}

void EvoMotor::runUntilStalled(int speed, bool blocking)
{
    if (blocking)
    {
        this->pauseMotorTask();
        this->move(speed);
        delay(300);
        while (this->getSpeed() > _stallThreshold)
        {
            vTaskDelay(1);
        }
        this->stop();
    }
    else
    {
        this->_targetSpeed = speed;
        this->_runMode = runMode::STALLED;
        this->resumeMotorTask();
    }
}

void EvoMotor::pauseMotorTask()
{
    if (!this->motorTaskHandle) return;
    // A worker must finish writing stop outputs before yielding. Suspending
    // itself here would stop execution inside brake()/coast() before the I/O.
    if (xTaskGetCurrentTaskHandle() == this->motorTaskHandle)
    {
        this->_runMode = runMode::NONE;
        return;
    }
    if (!this->motorTaskSuspended)
    {
        this->motorTaskSuspended = true;
        // Do not suspend the worker in the middle of an SPI exchange or a motion
        // command: it would keep the bus or the controller locked for every other motor.
        bool engine = _board && EvoMotionEngine::lock();
        bool locked = _board && xSemaphoreTake(_board->_mutex, pdMS_TO_TICKS(2000)) == pdTRUE;
        vTaskSuspend(this->motorTaskHandle);
        if (locked) xSemaphoreGive(_board->_mutex);
        if (engine) EvoMotionEngine::unlock();
    }
}

void EvoMotor::resumeMotorTask()
{
    if (!this->motorTaskHandle) return;
    if (this->motorTaskSuspended)
    {
        this->motorTaskSuspended = false;
        vTaskResume(this->motorTaskHandle);
    }
}

void EvoMotor::motorControlTask(void *parameter)
{
    EvoMotor *motor = static_cast<EvoMotor *>(parameter);
    int _motorSpeed;
    int timeNow;
    int count = 0;
    int _error = 0, _previousError = 0;
    for (;;)
    {
        switch (motor->_runMode)
        {
        case runMode::NONE:
            break;
        case runMode::TIME:
            motor->resetAngle();
            motor->move(motor->_targetSpeed);
            timeNow = millis();
            while ((millis() - timeNow) < motor->_targetValue)
                vTaskDelay(1);
            motor->stop();
            motor->pauseMotorTask();
            break;
        case runMode::ANGLE:
            motor->resetAngle();
            motor->move(motor->_targetSpeed);
            while (abs(motor->getAngle()) < abs(motor->_targetValue))
                vTaskDelay(1);
            motor->stop();
            motor->pauseMotorTask();
            break;
        case runMode::COUNT:
            motor->resetCount();
            motor->move(motor->_targetSpeed);
            while (abs(motor->getCount()) < abs(motor->_targetValue))
                vTaskDelay(1);
            motor->stop();
            motor->pauseMotorTask();
            break;
        case runMode::TARGET:
            count = 0;
            _error = 0;
            _previousError = 0;
            for (;;)
            {
                _error = motor->_targetValue - motor->getAngle();
                _motorSpeed = _error * motor->_kp + (_error - _previousError) * motor->_kd;
                _motorSpeed = constrain(_motorSpeed, 0 - motor->_targetSpeed, motor->_targetSpeed);
                motor->move(_motorSpeed);
                _previousError = _error;
                if (abs(motor->getAngle() - motor->_targetValue) < 3)
                {
                    count++;
                    if (count > 10)
                    {
                        break;
                    }
                }
                else
                {
                    count = 0;
                }
                vTaskDelay(1);
            }
            switch (motor->_targetThen)
            {
            case BRAKE:
                motor->brake();
                motor->pauseMotorTask();
                break;
            case COAST:
                motor->coast();
                motor->pauseMotorTask();
                break;
            case HOLD:
                motor->_runMode = runMode::HOLDPOS;
                break;
            default:
                break;
            }
            break;
        case runMode::STALLED:
            motor->move(motor->_targetSpeed);
            delay(300);
            while (abs(motor->getSpeed()) > motor->_stallThreshold)
            {
                vTaskDelay(1);
            }
            motor->stop();
            motor->pauseMotorTask();
            break;
        case runMode::HOLDPOS:
            _error = motor->_targetValue - motor->getAngle();
            _motorSpeed = _error * motor->_kp + (_error - _previousError) * motor->_kd;
            _motorSpeed = constrain(_motorSpeed, 0 - motor->_targetSpeed, motor->_targetSpeed);
            motor->move(_motorSpeed);
            _previousError = _error;
            vTaskDelay(1);
            break;
        }

        vTaskDelay(10);
    }
}

void EvoMotor::motorSpeedTask(void *parameter)
{
    EvoMotor *motor = static_cast<EvoMotor *>(parameter);
    long lastEncoder = 0, currentEncoder = 0;
    for (;;)
    {
        // Encoderless types have no angle sample to refresh the RP motor lease.
        if (motor->_board && motor->_countPerRevolution == 0)
            motor->_board->heartbeat();
        currentEncoder = motor->getAngle();
        motor->_measuredSpeed = (currentEncoder - lastEncoder) * 10;
        lastEncoder = currentEncoder;
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

int EvoMotor::getSpeed()
{
    return this->_measuredSpeed;
}
