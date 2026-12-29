#include "EvoIMU.h"

using evolib::Axis;

EvoIMU::~EvoIMU()
{
    I2CGuard guard; // the task is not reading now
    if (_task)
        vTaskDelete(_task);
    delete _sensor;
}

bool EvoIMU::begin()
{
    // With the compass, as programs with the older functions have always had it.
    // The first of the other functions starts the sensor again without it.
    I2CGuard guard;
    return _gyroOnly || start(false, 850); // the sensor can take 850 ms to boot
}

bool EvoIMU::start(bool gyroOnly, uint32_t waitMs)
{
    I2CGuard guard;
    delete _sensor;
    _sensor = nullptr;
    _gyroOnly = false;
    auto &bus = I2CDevice::getInstance();
    bus.selectChannel(_channel);
    // The module's address depends on how it is wired.
    const uint32_t begun = millis();
    while (!bus.isI2CConnected(_address = BNO055_ADDRESS_A) && !bus.isI2CConnected(_address = BNO055_ADDRESS_B))
    {
        if (millis() - begun >= waitMs)
            return false;
        delay(10);
    }
    auto *sensor = new Adafruit_BNO055(55, _address);
    if (!sensor->begin(gyroOnly ? OPERATION_MODE_IMUPLUS : OPERATION_MODE_NDOF))
    {
        delete sensor;
        return false;
    }
    _sensor = sensor;
    _gyroOnly = gyroOnly;
    if (gyroOnly)
    {
        delay(50);
        float euler[3];
        if (vector(Adafruit_BNO055::VECTOR_EULER, 16, euler))
            _last = euler[0];
    }
    return true;
}

// The Adafruit driver returns zeros when a reading fails, which looks like a valid heading.
bool EvoIMU::read(uint8_t reg, uint8_t *data, int size)
{
    I2CGuard guard;
    if (!_gyroOnly && !start(true))
        return false;
    auto &bus = I2CDevice::getInstance();
    bus.selectChannel(_channel);
    TwoWire &wire = bus.getBus();
    wire.beginTransmission(_address);
    wire.write(reg);
    if (wire.endTransmission(false) != 0 || wire.requestFrom(_address, uint8_t(size)) != size)
        return false;
    for (int i = 0; i < size; ++i)
        data[i] = wire.read();
    return true;
}

bool EvoIMU::vector(uint8_t reg, float scale, float (&v)[3])
{
    uint8_t raw[6];
    const bool good = read(reg, raw, 6);
    for (int i = 0; i < 3; ++i)
        v[i] = good ? int16_t(raw[2 * i] | raw[2 * i + 1] << 8) / scale : NAN;
    return good;
}

bool EvoIMU::measure()
{
    I2CGuard guard;
    float euler[3];
    if (!vector(Adafruit_BNO055::VECTOR_EULER, 16, euler))
        return false;
    const uint32_t now = micros();
    portENTER_CRITICAL(&_mux);
    _turned += remainderf(euler[0] - _last, 360);
    _measuredUs = now;
    portEXIT_CRITICAL(&_mux);
    _last = euler[0];
    return true;
}

void EvoIMU::run(void *parameter)
{
    EvoIMU &imu = *static_cast<EvoIMU *>(parameter);
    for (int i = 0;; ++i)
    {
        imu.measure();
        // After a power dip the sensor restarts with another heading and mode.
        uint8_t mode;
        if (i % 10 == 0 && imu.read(Adafruit_BNO055::BNO055_OPR_MODE_ADDR, &mode, 1) && (mode & 15) != OPERATION_MODE_IMUPLUS)
            imu._restarted = true;
        delay(10);
    }
}

bool EvoIMU::startHeading()
{
    if (_restarted)
    {
        // Set it up again. The heading continues from the last value.
        if (!start(true))
            return false;
        _restarted = false;
    }
    if (!measure())
        return false;
    if (!_task && xTaskCreatePinnedToCore(run, "Evo gyro", 4096, this, 5, &_task, 1) != pdPASS)
        _task = nullptr;
    return _task;
}

bool EvoIMU::latestHeading(double &degrees, uint32_t &us)
{
    portENTER_CRITICAL(&_mux);
    degrees = _turned;
    us = _measuredUs;
    portEXIT_CRITICAL(&_mux);
    return !_restarted;
}

bool EvoIMU::ready()
{
    uint8_t status;
    return read(Adafruit_BNO055::BNO055_CALIB_STAT_ADDR, &status, 1) && (status >> 4 & 3) == 3;
}

bool EvoIMU::stationary()
{
    float rate[3];
    return vector(Adafruit_BNO055::VECTOR_GYROSCOPE, 16, rate) && fabsf(rate[0]) < 2 && fabsf(rate[1]) < 2 && fabsf(rate[2]) < 2;
}

float EvoIMU::heading()
{
    I2CGuard guard;
    return measure() ? _turned + _offset : NAN;
}

void EvoIMU::reset_heading(float angle)
{
    I2CGuard guard;
    if (measure())
        _offset = angle - _turned;
}

EvoIMU::Tilt EvoIMU::tilt()
{
    float euler[3];
    vector(Adafruit_BNO055::VECTOR_EULER, 16, euler);
    return {euler[2], euler[1]};
}

float EvoIMU::angular_velocity(Axis axis)
{
    float rate[3];
    vector(Adafruit_BNO055::VECTOR_GYROSCOPE, 16, rate);
    return rate[int(axis)];
}

float EvoIMU::acceleration(Axis axis)
{
    float a[3];
    vector(Adafruit_BNO055::VECTOR_ACCELEROMETER, 100, a);
    return a[int(axis)] * 1000;
}

// ------------------------------------------------------------ Older functions

void EvoIMU::resetHeading()
{
    _referenceHeading = this->getEulerX();
    _rotationCount = 0;
}

float EvoIMU::getRelativeHeading()
{
    float heading = (this->getEulerX() - _referenceHeading);
    float relativeHeading = fmod((heading + 180.0), 360.0) - 180.0;
    if (relativeHeading <= -180.0)
    {
        relativeHeading += 360.0;
    }

    float delta = relativeHeading - _lastRelativeHeading;

    if (delta >= 180.0)
    {
        _rotationCount--;
    }
    else if (delta <= -180.0)
    {
        _rotationCount++;
    }
    _lastRelativeHeading = relativeHeading;
    float continuousHeading = relativeHeading + (_rotationCount * 360.0);

    return continuousHeading;
}

void EvoIMU::getEuler(float *x, float *y, float *z)
{
    I2CGuard guard;
    *x = *y = *z = 0;
    if (!_sensor && !start(false))
        return;
    I2CDevice::getInstance().selectChannel(_channel);
    sensors_event_t event;
    _sensor->getEvent(&event);
    *x = event.orientation.x;
    *y = event.orientation.y;
    *z = event.orientation.z;
}

float EvoIMU::getEulerX()
{
    float x, y, z;
    getEuler(&x, &y, &z);
    return x;
}

float EvoIMU::getEulerY()
{
    float x, y, z;
    getEuler(&x, &y, &z);
    return y;
}

float EvoIMU::getEulerZ()
{
    float x, y, z;
    getEuler(&x, &y, &z);
    return z;
}
