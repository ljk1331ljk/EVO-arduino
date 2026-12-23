// The functions of EvoMotor that take degrees and degrees per second.
#include "EvoMotor.h"
#include "../robotics/EvoMotion.h"

using evolib::Acceleration;

namespace
{
    // A single motor is controlled as if it drove a 64 mm wheel, the size the gains were tuned on.
    constexpr float MotorWheel = 64;
}

EvoMotionGroup &EvoMotor::group()
{
    if (!_group)
        _group = new EvoMotionGroup(this, nullptr);
    return *_group;
}

float EvoMotor::mmPerDegree() const { return PI * MotorWheel / 360 * _gear; }

// Starts the speed controller at the first command that needs it.
bool EvoMotor::controlled()
{
    EvoMotionGroup &g = group();
    if (g.ready())
        return true;
    if (!SelectedEvoController::HAS_MOTOR_CONTROLLER)
        return g.fail("this board has no motor controller for speed-controlled moves");
    if (!begin())
        return g.fail(_board ? "the motor controller does not answer" : "call begin() on the board first");
    if (_countPerRevolution <= 0)
        return g.fail("the motors need encoders");
    g.setRobot(MotorWheel, MotorWheel, 0);
    return g.begin();
}

// Once the controller has been used, stopping goes through it as well. Before that, EvoMotor stops the motor itself.
bool EvoMotor::haltControlled(MotorStop how) { return _group && _group->ready() && _group->halt(how); }

// Degrees where the controller measures 0. setCount() and resetAngle() move it.
double EvoMotor::groupOffset() const
{
    return static_cast<int32_t>(_group->zeroCount() + static_cast<uint32_t>(_remoteOffset)) * 360.0 / _countPerRevolution / _gear;
}

float EvoMotor::angle()
{
    double c, h;
    if (_group && _group->ready())
        return _group->position(c, h) ? static_cast<float>(c / mmPerDegree() + groupOffset()) : NAN;
    return _countPerRevolution > 0 ? getCount() * 360.0 / _countPerRevolution / _gear : 0;
}

void EvoMotor::reset_angle(float angle)
{
    if (_countPerRevolution > 0)
        setCount(lround(static_cast<double>(angle) * _gear * _countPerRevolution / 360));
}

float EvoMotor::speed()
{
    if (!_group || !_group->active())
        return getSpeed() / _gear;
    float c, h;
    _group->velocity(c, h);
    return c / mmPerDegree();
}

bool EvoMotor::stalled() const { return _group && _group->stalled(); }
bool EvoMotor::done() const { return !_group || _group->done(); }
const char *EvoMotor::last_error() const { return _group ? _group->error() : ""; }

void EvoMotor::limits(float speed, Acceleration acceleration)
{
    _maxSpeed = fabsf(speed);
    _acceleration = acceleration;
}

void EvoMotor::set_profile(const EvoMotorProfile &profile)
{
    group().profile = profile;
    group().customProfile = true;
}

static EvoMotionGroup::Limits scaled(float speed, float most, const Acceleration &a, float mm)
{
    return {fminf(fabsf(speed), most) * mm, a.accel * mm, a.decel * mm};
}

bool EvoMotor::run_speed(float speed)
{
    const auto l = scaled(speed, _maxSpeed, _acceleration, mmPerDegree());
    return controlled() && _group->drive(speed < 0 ? -l.speed : l.speed, 0, l, l);
}

bool EvoMotor::dc(float duty) { return controlled() && _group->power(constrain(duty, -100.f, 100.f) * 40.95f); }

bool EvoMotor::run_time(float speed, uint32_t time, MotorStop then, bool wait)
{
    return controlled() && _group->moveFor(time / 1000.f, speed, scaled(speed, _maxSpeed, _acceleration, mmPerDegree()), then, wait);
}

bool EvoMotor::run_angle(float speed, float rotation_angle, MotorStop then, bool wait)
{
    return controlled() && _group->move((speed < 0 ? -rotation_angle : rotation_angle) * mmPerDegree(), 0,
                                        scaled(speed, _maxSpeed, _acceleration, mmPerDegree()), then, wait);
}

bool EvoMotor::run_target(float speed, float target_angle, MotorStop then, bool wait)
{
    return controlled() && _group->moveTo((target_angle - groupOffset()) * mmPerDegree(),
                                          scaled(speed, _maxSpeed, _acceleration, mmPerDegree()), then, wait);
}

float EvoMotor::run_until_stalled(float speed, MotorStop then, float duty_limit)
{
    const auto l = scaled(speed, _maxSpeed, _acceleration, mmPerDegree());
    if (!controlled() || !_group->driveUntilStalled(speed < 0 ? -l.speed : l.speed, l, then, constrain(duty_limit, 0.f, 100.f) * 40))
        return NAN;
    return angle();
}

bool EvoMotor::track_target(float target_angle)
{
    return controlled() && _group->track((target_angle - groupOffset()) * mmPerDegree(), _maxSpeed * mmPerDegree());
}
