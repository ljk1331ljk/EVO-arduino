#include "EvoRobotics.h"

namespace evo
{
    namespace
    {
        // A single motor is controlled as if it drove a 64 mm wheel, the size the gains were tuned on.
        constexpr float MotorWheel = 64;

        MotorStop native(Stop how) { return how == Stop::COAST ? COAST : how == Stop::BRAKE ? BRAKE : HOLD; }
    }

    // ------------------------------------------------------------ Motor

    Motor::Motor(MotorPort port, Direction positive_direction, float gear_ratio, MotorType type)
        : _motor(port, type, positive_direction == Direction::COUNTERCLOCKWISE), _group(&_motor, nullptr),
          _gear(gear_ratio > 0 ? gear_ratio : 1), _mmPerDegree(PI * MotorWheel / 360 * _gear)
    {
    }

    bool Motor::begin()
    {
        if (_group.ready())
            return true;
        // Without a board, EvoMotor would set up the EVOX1 pins instead.
        if (!EvoX1EV2::motorBoard())
            return _group.fail("call hub.begin() first");
        _motor.begin();
        _group.setRobot(MotorWheel, MotorWheel, 0);
        return _group.begin();
    }

    EvoMotionGroup::Limits Motor::limits(float speed) const
    {
        return {fminf(fabsf(speed), _maxSpeed) * _mmPerDegree, _acceleration.accel * _mmPerDegree, _acceleration.decel * _mmPerDegree};
    }

    void Motor::limits(float speed, Acceleration acceleration)
    {
        _maxSpeed = fabsf(speed);
        _acceleration = acceleration;
    }

    void Motor::set_profile(const EvoMotorProfile &profile)
    {
        _group.profile = profile;
        _group.customProfile = true;
    }

    float Motor::angle()
    {
        double c, h;
        if (!begin() || !_group.position(c, h))
            return NAN;
        return c / _mmPerDegree + _offset;
    }

    void Motor::reset_angle(float angle)
    {
        const float now = this->angle();
        if (!isnan(now))
            _offset += angle - now;
    }

    float Motor::speed()
    {
        if (!begin())
            return 0;
        if (!_group.active())
            return _motor.getSpeed() / _gear;
        float c, h;
        _group.velocity(c, h);
        return c / _mmPerDegree;
    }

    bool Motor::halt(Stop how) { return begin() && _group.halt(native(how)); }

    bool Motor::run(float speed)
    {
        const float most = constrain(speed, -_maxSpeed, _maxSpeed) * _mmPerDegree;
        return begin() && _group.drive(most, 0, limits(speed), limits(speed));
    }

    bool Motor::dc(float duty) { return begin() && _group.power(constrain(duty, -100.f, 100.f) * 40.95f); }

    bool Motor::run_time(float speed, uint32_t time, Stop then, bool wait)
    {
        return begin() && _group.moveFor(time / 1000.f, speed, limits(speed), native(then), wait);
    }

    bool Motor::run_angle(float speed, float rotation_angle, Stop then, bool wait)
    {
        return begin() && _group.move((speed < 0 ? -rotation_angle : rotation_angle) * _mmPerDegree, 0, limits(speed), native(then), wait);
    }

    bool Motor::run_target(float speed, float target_angle, Stop then, bool wait)
    {
        return begin() && _group.moveTo((target_angle - _offset) * _mmPerDegree, limits(speed), native(then), wait);
    }

    float Motor::run_until_stalled(float speed, Stop then, float duty_limit)
    {
        const float most = constrain(speed, -_maxSpeed, _maxSpeed) * _mmPerDegree;
        if (!begin() || !_group.driveUntilStalled(most, limits(speed), native(then), constrain(duty_limit, 0.f, 100.f) * 40))
            return NAN;
        return angle();
    }

    bool Motor::track_target(float target_angle)
    {
        return begin() && _group.track((target_angle - _offset) * _mmPerDegree, _maxSpeed * _mmPerDegree);
    }

    // ------------------------------------------------------------ DriveBase

    DriveBase::DriveBase(Motor &left_motor, Motor &right_motor, float wheel_diameter, float axle_track, float trim)
        : _left(left_motor), _right(right_motor), _group(&left_motor._motor, &right_motor._motor), _wheel(wheel_diameter),
          _track(axle_track), _trim(trim), _mmPerDegree(axle_track / 2 * DEG_TO_RAD), _settings{330, {400, 300}, 0, 0}
    {
        settings(330, {400, 300});
    }

    void DriveBase::settings(float straight_speed, Acceleration a, float turn_rate, Acceleration turn_acceleration)
    {
        _settings = {fabsf(straight_speed), a, fabsf(turn_rate), turn_acceleration};
    }

    void DriveBase::settings(float straight_speed, Acceleration a)
    {
        const float share = 0.6f / _mmPerDegree;
        settings(straight_speed, a, straight_speed * share, {a.accel * share, a.decel * share});
    }

    bool DriveBase::begin()
    {
        if (_group.ready())
            return true;
        if (!(_wheel >= 10 && _wheel <= 500) || !(_track >= 20 && _track <= 2000) || !(fabsf(_trim) <= 0.2f))
            return _group.fail("the wheel diameter, axle track or trim is out of range");
        if (_left._gear != _right._gear)
            return _group.fail("both motors need the same gear ratio");
        if (!_left.begin())
            return _group.fail(_left.last_error());
        if (!_right.begin())
            return _group.fail(_right.last_error());
        if (_left._group.customProfile)
        {
            _group.profile = _left._group.profile;
            _group.customProfile = true;
        }
        _group.setRobot(_wheel / _left._gear, _track, _trim);
        return _group.begin();
    }

    EvoMotionGroup::Limits DriveBase::straightLimits() const
    {
        return {_settings.straight_speed, _settings.straight_acceleration.accel, _settings.straight_acceleration.decel};
    }

    EvoMotionGroup::Limits DriveBase::turnLimits() const
    {
        return {_settings.turn_rate * _mmPerDegree, _settings.turn_acceleration.accel * _mmPerDegree,
                _settings.turn_acceleration.decel * _mmPerDegree};
    }

    // c is the distance of the centre and h that of the left wheel around the centre.
    bool DriveBase::path(float c, float h, Stop then, bool wait)
    {
        if (!ready())
            return false;
        // The longer of the two sets the pace. Neither may exceed its own limits.
        const float length = fmaxf(fabsf(c), fabsf(h));
        const auto s = straightLimits(), t = turnLimits();
        const float byC = fabsf(c) > 0 ? length / fabsf(c) : INFINITY, byH = fabsf(h) > 0 ? length / fabsf(h) : INFINITY;
        EvoMotionGroup::Limits l = {fminf(s.speed * byC, t.speed * byH), fminf(s.accel * byC, t.accel * byH), fminf(s.decel * byC, t.decel * byH)};
        if (!(length > 0))
            l = s;
        return _group.move(c, h, l, native(then), wait);
    }

    bool DriveBase::straight(float distance, Stop then, bool wait) { return path(distance, 0, then, wait); }

    bool DriveBase::turn(float angle, Stop then, bool wait, bool absolute)
    {
        if (!ready())
            return false;
        if (absolute)
            return _group.turnTo((angle - _angle) * _mmPerDegree, turnLimits(), native(then), wait);
        return path(0, angle * _mmPerDegree, then, wait);
    }

    bool DriveBase::arc(float radius, float angle, Stop then, bool wait)
    {
        if (!(fabsf(radius) > 0))
            return _group.fail("the radius cannot be zero: use turn()");
        return path(fabsf(radius) * angle * DEG_TO_RAD, (radius < 0 ? -angle : angle) * _mmPerDegree, then, wait);
    }

    bool DriveBase::arc_distance(float radius, float distance, Stop then, bool wait)
    {
        return arc(radius, distance / fabsf(radius) * RAD_TO_DEG, then, wait);
    }

    bool DriveBase::drive(float speed, float turn_rate)
    {
        return ready() && _group.drive(speed, turn_rate * _mmPerDegree, straightLimits(), turnLimits());
    }

    bool DriveBase::use_gyro(EvoHeading &gyro)
    {
        if (!ready() || !_group.useGyro(&gyro))
            return false;
        _gyro = &gyro;
        return true;
    }

    bool DriveBase::use_gyro(bool on)
    {
        if (on && !_gyro)
            return _group.fail("set the gyro first: use_gyro(imu)");
        return ready() && _group.useGyro(on ? _gyro : nullptr);
    }

    bool DriveBase::halt(Stop how) { return ready() && _group.halt(native(how)); }

    DriveBase::State DriveBase::state()
    {
        double c, h;
        if (!ready() || !_group.position(c, h))
            return {NAN, 0, NAN, 0};
        float speed, turn;
        _group.velocity(speed, turn);
        return {float(c + _distance), speed, float(h / _mmPerDegree + _angle), turn / _mmPerDegree};
    }

    bool DriveBase::reset(float distance, float angle)
    {
        double c, h;
        if (!stop() || !_group.position(c, h))
            return false;
        _distance = distance - c;
        _angle = angle - h / _mmPerDegree;
        return true;
    }
}
