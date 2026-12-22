#include "EvoDriveBase.h"

EvoDriveBase::EvoDriveBase(EvoMotor &left, EvoMotor &right) : _group(&left, &right) {}

void EvoDriveBase::setRobot(float wheelDiameter, float wheelSpacing, float trim)
{
    _wheel = wheelDiameter;
    _track = wheelSpacing;
    _trim = trim;
}

void EvoDriveBase::setMotion(float topSpeed, float acceleration, float deceleration)
{
    _motion = {topSpeed, acceleration, deceleration};
}

void EvoDriveBase::setTopSpeed(float topSpeed) { _motion.speed = topSpeed; }
void EvoDriveBase::setAcceleration(float acceleration) { _motion.accel = acceleration; }
void EvoDriveBase::setDeceleration(float deceleration) { _motion.decel = deceleration; }

void EvoDriveBase::setMotorProfile(const EvoMotorProfile &profile)
{
    _group.profile = profile;
    _group.customProfile = true;
}

bool EvoDriveBase::begin() { return _group.begin(); }

bool EvoDriveBase::straight(float distance, bool blocking)
{
    return straight(distance, _motion.speed, _motion.accel, _motion.decel, blocking);
}

bool EvoDriveBase::straight(float distance, float topSpeed, float acceleration, float deceleration, bool blocking)
{
    if (!_group.done())
        return false; // leave the running move and its result alone
    // Written so that NaN fails too.
    if (!(_wheel >= 10 && _wheel <= 500) || !(_track >= 20 && _track <= 2000) || !(fabsf(_trim) <= 0.2f))
        return _group.fail("set the wheel diameter and spacing with setRobot()");
    if (!(fabsf(distance) >= 20 && fabsf(distance) <= 20000))
        return _group.fail("the distance must be 20 to 20000 mm");
    if (!_group.ready() && !_group.begin())
        return false;
    _group.setRobot(_wheel, _track, _trim);
    double h;
    if (!_group.position(_start, h))
        return _group.fail("the motor controller does not answer");
    return _group.move(distance, 0, {topSpeed, acceleration, deceleration}, BRAKE, blocking);
}

void EvoDriveBase::stop()
{
    if (_group.ready())
        _group.halt(BRAKE);
}

float EvoDriveBase::lastDistance()
{
    double c, h;
    return _group.position(c, h) ? c - _start : 0;
}
