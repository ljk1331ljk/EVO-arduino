#include "EvoTOF.h"

EvoTOF::EvoTOF(I2CChannel channel)
{
    _channel = channel;
}

bool EvoTOF::begin(bool continuous)
{
    I2CGuard guard;
    i2CDevice.selectChannel(_channel);
    _ready = this->lox.init();
    if (!_ready)
    {
        return false;
    }
    _continuous = continuous;
    if (continuous)
    {
        lox.startContinuous();
        delay(50);
    }
    return true;
}

int EvoTOF::distance()
{
    I2CGuard guard;
    if (!_ready && !begin())
        return 2000;
    const int mm = _continuous ? getDistanceContinuous() : getDistance();
    return mm < 0 || mm > 2000 ? 2000 : mm;
}

int EvoTOF::getDistance()
{
    I2CGuard guard;
    i2CDevice.selectChannel(_channel);
    if (lox.timeoutOccurred())
    {
        return -1;
    }
    else
    {
        return lox.readRangeSingleMillimeters();
    }
}
int EvoTOF::getDistanceContinuous()
{
    I2CGuard guard;
    i2CDevice.selectChannel(_channel);
    if (lox.timeoutOccurred())
    {
        return -1;
    }
    else
    {
        return lox.readRangeContinuousMillimeters();
    }
}

void EvoTOF::setLongRange(bool enable)
{
    I2CGuard guard;
    i2CDevice.selectChannel(_channel);
    if (enable)
    {
        lox.setSignalRateLimit(0.1);
        lox.setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, 18);
        lox.setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, 14);
    }
    else
    {
        // restore default settings
        lox.setSignalRateLimit(0.25);
        lox.setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, 14);
        lox.setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, 10);
    }
}

void EvoTOF::setHighAccuracyMode()
{
    I2CGuard guard;
    i2CDevice.selectChannel(_channel);
    // increase timing budget to 200 ms (default is about 33 ms)
    lox.setMeasurementTimingBudget(200000);
}

void EvoTOF::setHighSpeedMode()
{
    I2CGuard guard;
    i2CDevice.selectChannel(_channel);
    // decrease timing budget to 20 ms
    lox.setMeasurementTimingBudget(20000);
}
