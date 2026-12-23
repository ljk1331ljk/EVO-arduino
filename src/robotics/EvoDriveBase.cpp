#include "EvoDriveBase.h"

namespace
{
    // Shared by every robot. Position and heading gains are per second, so they
    // do not depend on the robot's size. Tuned on a 64 mm wheel, 124 mm robot.
    constexpr float SpeedP = 20, SpeedI = 100;                     // power per rpm, per rpm*s
    constexpr float PositionP = 6;                                 // 1/s
    constexpr float HeadingP = 28, HeadingI = 200, HeadingD = 0.08f; // 1/s, 1/s^2, s
    constexpr float LaunchSpeed = 60;                              // mm/s, joins the profile here
    constexpr int MaxPower = 4000, MinPower = -600;                // small reverse power slows a wheel
    constexpr uint32_t PeriodUs = 10000;                           // 100 Hz

    // Speed follows a smoothstep up, a cruise and a smoothstep down.
    struct SCurve
    {
        float dist, v, up, down, cruise;
        SCurve(float distance, float topSpeed, float accel, float decel) : dist(distance)
        {
            v = fminf(topSpeed, sqrtf(distance / (0.75f * (1 / accel + 1 / decel))));
            up = 1.5f * v / accel;
            down = 1.5f * v / decel;
            cruise = fmaxf(0, distance / v - (up + down) / 2);
        }
        float total() const { return up + cruise + down; }
        float ramp(float u, float time) const { return v * time * (u * u * u - u * u * u * u / 2); }
        void at(float t, float &x, float &speed, float &accel) const
        {
            if (t < up)
            {
                float u = t / up;
                x = ramp(u, up);
                speed = v * u * u * (3 - 2 * u);
                accel = v * 6 * u * (1 - u) / up;
            }
            else if (t < up + cruise)
            {
                x = v * up / 2 + v * (t - up);
                speed = v;
                accel = 0;
            }
            else if (t < total())
            {
                float u = (total() - t) / down;
                x = dist - ramp(u, down);
                speed = v * u * u * (3 - 2 * u);
                accel = -v * 6 * u * (1 - u) / down;
            }
            else
            {
                x = dist;
                speed = accel = 0;
            }
        }
    };
}

EvoDriveBase::EvoDriveBase(EvoMotor &left, EvoMotor &right) : _left(left), _right(right) {}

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

void EvoDriveBase::setTopSpeed(float topSpeed) { _motion.topSpeed = topSpeed; }
void EvoDriveBase::setAcceleration(float acceleration) { _motion.acceleration = acceleration; }
void EvoDriveBase::setDeceleration(float deceleration) { _motion.deceleration = deceleration; }

void EvoDriveBase::setMotorProfile(const EvoMotorProfile &profile)
{
    _profile = profile;
    _customProfile = true;
}

bool EvoDriveBase::begin()
{
    _ready = false;
    if (_moving)
        return fail("a move is running");
    _board = _left._board;
    if (!_board || _right._board != _board)
        return fail("needs an EvoX1EV2: call begin() on the board and both motors first");
    if (!_left._remotePort || !_right._remotePort || _left._remotePort == _right._remotePort)
        return fail("the motors need two different ports");
    if (_left._motorType != _right._motorType || _left._countPerRevolution != _right._countPerRevolution)
        return fail("both motors must be the same type");
    if (_left._countPerRevolution <= 0)
        return fail("the motors need encoders");
    if (!_customProfile && !evoMotorProfile(_left._motorType, _profile))
        return fail("no profile for this motor type: use setMotorProfile()");
    if (!(_profile.perRpm > 0) || !(_profile.offset >= 0) || !(_profile.perAccel >= 0))
        return fail("the motor profile is not valid");
    if (!_board->connected())
        return fail("the motor controller does not answer");
    if (!_board->supportsSlowDecay() || !_board->supportsMotorBatch())
        return fail("needs RP2354B firmware 1.3 or newer");
    _error = "";
    return _ready = true;
}

bool EvoDriveBase::straight(float distance, bool blocking)
{
    return start(distance, _motion, blocking);
}

bool EvoDriveBase::straight(float distance, float topSpeed, float acceleration, float deceleration, bool blocking)
{
    return start(distance, {topSpeed, acceleration, deceleration}, blocking);
}

bool EvoDriveBase::start(float distance, const Motion &motion, bool blocking)
{
    if (_moving)
        return false; // leave the running move and its result alone
    if (!_ready && !begin())
        return false;
    // Written so that NaN fails too.
    if (!(_wheel >= 10 && _wheel <= 500) || !(_track >= 20 && _track <= 2000) || !(fabsf(_trim) <= 0.2f))
        return fail("set the wheel diameter and spacing with setRobot()");
    if (!(fabsf(distance) >= 20 && fabsf(distance) <= 20000))
        return fail("the distance must be 20 to 20000 mm");
    if (!(motion.topSpeed >= 20 && motion.topSpeed <= 5000) || !(motion.acceleration >= 20 && motion.acceleration <= 20000) ||
        !(motion.deceleration >= 20 && motion.deceleration <= 20000))
        return fail("top speed, acceleration or deceleration is out of range");

    _target = distance;
    _active = motion;
    _distance = 0;
    _error = "";
    _abort = false;
    _ok = false;
    _moving = true;
    // Above user programs, which would otherwise delay the 100 Hz loop.
    if (xTaskCreatePinnedToCore(moveTask, "Evo drive", 6144, this, 10, nullptr, 1) != pdPASS)
    {
        _moving = false;
        return fail("not enough memory");
    }
    if (!blocking)
        return true;
    while (_moving)
        delay(1);
    return _ok;
}

void EvoDriveBase::stop()
{
    if (_moving)
    {
        _abort = true;
        while (_moving)
            delay(1);
    }
    else if (_board)
        brakeWheels();
}

void EvoDriveBase::moveTask(void *parameter)
{
    EvoDriveBase *robot = static_cast<EvoDriveBase *>(parameter);
    // Stop the motors' own position tasks from writing power during the move.
    robot->_left.pauseMotorTask();
    robot->_right.pauseMotorTask();
    bool ok = robot->_board->motorSlowDecay(true) ? robot->runMove() : robot->fail("the motor controller does not answer");
    // Always leave both wheels braked and the PWM mode as other code expects it.
    // If the link is down, the controller stops the motors by itself in 0.5 s.
    if (!robot->brakeWheels() && ok)
        ok = robot->fail("the motor controller does not answer");
    if (!robot->_board->motorSlowDecay(false) && ok)
        ok = robot->fail("the motor controller does not answer");
    robot->_ok = ok;
    robot->_moving = false;
    vTaskDelete(nullptr);
}

bool EvoDriveBase::fail(const char *reason)
{
    _error = reason;
    return false;
}

// Both wheels change in one message. Positive power drives forward.
bool EvoDriveBase::power(int left, int right)
{
    int32_t duties[6] = {0}, counts[6];
    int l = _left._remotePort - 1, r = _right._remotePort - 1;
    duties[l] = left == EVO_DUTY_BRAKE ? left : (_left._motorFlip ? -left : left);
    duties[r] = right == EVO_DUTY_BRAKE ? right : (_right._motorFlip ? -right : right);
    return _board->motorBatch((1u << l) | (1u << r), duties, counts);
}

bool EvoDriveBase::brakeWheels() { return power(EVO_DUTY_BRAKE, EVO_DUTY_BRAKE); }

// Both wheels from the same moment. Unsigned arithmetic keeps wrapping defined.
bool EvoDriveBase::readWheels(int32_t (&counts)[2])
{
    int32_t all[6];
    if (!_board->motorCounts(all))
        return false;
    EvoMotor *motors[2] = {&_left, &_right};
    for (int w = 0; w < 2; ++w)
    {
        uint32_t raw = static_cast<uint32_t>(all[motors[w]->_remotePort - 1]);
        counts[w] = static_cast<int32_t>(motors[w]->_remoteEncoderFlip ? 0u - raw : raw);
    }
    return true;
}

// Brakes until neither encoder has changed for 50 ms.
bool EvoDriveBase::waitStill()
{
    int32_t before[2], now[2];
    if (!brakeWheels() || !readWheels(before))
        return fail("the motor controller does not answer");
    for (int quiet = 0, i = 0; i < 200; ++i)
    {
        delay(10);
        if (!readWheels(now))
            return fail("the motor controller does not answer");
        quiet = now[0] == before[0] && now[1] == before[1] ? quiet + 1 : 0;
        if (quiet >= 5)
            return true;
        before[0] = now[0];
        before[1] = now[1];
    }
    return fail("the wheels did not come to rest");
}

bool EvoDriveBase::runMove()
{
    const int sign = _target < 0 ? -1 : 1;
    const float countsPerTurn = _left._countPerRevolution;
    const float mmPerCount = PI * _wheel / countsPerTurn, rpmPerSpeed = 60 / (PI * _wheel);
    const float scale[2] = {1 + _trim / 2, 1 - _trim / 2};
    // Keep some power in reserve for steering and acceleration.
    const float fastest = 0.85f * (MaxPower - _profile.offset) / _profile.perRpm / rpmPerSpeed;
    const SCurve curve(fabsf(_target), fminf(_active.topSpeed, fastest), _active.acceleration, _active.deceleration);
    _plannedSpeed = curve.v;
    const float edge = fminf(LaunchSpeed, curve.v * 0.5f);
    auto feed = [&](float rpm, float accel)
    { return _profile.offset + _profile.perRpm * rpm + _profile.perAccel * accel; };

    int32_t start[2], now[2], previous[2];
    if (!waitStill())
        return false;
    if (!readWheels(start))
        return fail("the motor controller does not answer");
    auto counts = [&](int w)
    { return sign * static_cast<int32_t>(static_cast<uint32_t>(now[w]) - static_cast<uint32_t>(start[w])); };

    // Launch: raise the power until each wheel breaks away, then join the
    // profile where it is already above the sticking speed.
    bool moved[2] = {false, false};
    const uint32_t launch = millis();
    while (!(moved[0] && moved[1]))
    {
        int duty[2];
        for (int w = 0; w < 2; ++w)
        {
            int kick = min(3900, int(_profile.offset * 1.5f) + int(millis() - launch) * 8);
            duty[w] = sign * (moved[w] ? int(feed(edge * rpmPerSpeed, 0)) : kick);
        }
        if (!power(duty[0], duty[1]) || !readWheels(now))
            return fail("the motor controller does not answer");
        for (int w = 0; w < 2; ++w)
            moved[w] |= counts(w) >= 4;
        if (_abort)
            return fail("stopped");
        if (millis() - launch > 500)
            return fail("a wheel did not start: check the motor, its flip setting and its encoder");
    }

    float startTime = 0, x, v, a;
    do
    {
        startTime += 0.002f;
        curve.at(startTime, x, v, a);
    } while (v < edge);
    const float offset = (counts(0) + counts(1)) * 0.5f * mmPerCount - x;
    float integral[2] = {0, 0}, speed[2] = {0, 0}, lastHeading = 0, headingRate = 0, headingSum = 0;
    int stuck[2] = {0, 0};
    previous[0] = now[0];
    previous[1] = now[1];
    const uint32_t begin = micros();
    uint32_t last = begin, next = begin + PeriodUs;

    while (true)
    {
        if (int32_t(micros() - next) > int32_t(PeriodUs / 4))
            next = micros(); // running late: do not try to catch up
        while (int32_t(micros() - next) < 0)
            delay(1);
        next += PeriodUs;
        if (_abort)
            return fail("stopped");
        if (!readWheels(now))
            return fail("the motor controller does not answer");
        const uint32_t us = micros();
        const float t = startTime + (us - begin) * 1e-6f, dt = (us - last) * 1e-6f;
        last = us;
        curve.at(t, x, v, a);
        // Fade out the small position error left by the launch.
        x = fminf(curve.dist, x + offset * constrain(1 - (t - startTime) / fmaxf(0.1f, curve.up - startTime), 0.f, 1.f));

        const float travel[2] = {counts(0) * mmPerCount * scale[0], counts(1) * mmPerCount * scale[1]};
        const float centre = (travel[0] + travel[1]) / 2;

        // How far the left wheel leads, as a robot angle in degrees. A lead slows it.
        const float heading = (travel[0] - travel[1]) / _track * RAD_TO_DEG;
        headingRate += dt / (0.03f + dt) * ((heading - lastHeading) / dt - headingRate);
        lastHeading = heading;
        headingSum = constrain(headingSum + dt * heading, -1.f, 1.f);
        const float turn = -(HeadingP * heading + HeadingI * headingSum + HeadingP * HeadingD * headingRate) * DEG_TO_RAD * _track / 2;

        const bool ending = t > curve.up + curve.cruise;
        const float line = (ending ? fmaxf(v, edge) : v) + PositionP * constrain(x - centre, -15.f, 15.f);
        int duty[2];
        for (int w = 0; w < 2; ++w)
        {
            const float rpm = sign * int32_t(uint32_t(now[w]) - uint32_t(previous[w])) * 60.f / (countsPerTurn * dt);
            previous[w] = now[w];
            speed[w] += dt / (0.015f + dt) * (rpm - speed[w]);
            // Never stop a wheel during a move.
            const float goal = fmaxf((line + (w ? -turn : turn)) * rpmPerSpeed / scale[w], 10);
            const float error = goal - speed[w];
            const float u = feed(goal, a * rpmPerSpeed) + SpeedP * error + SpeedI * integral[w];
            if (u > MinPower && u < MaxPower)
                integral[w] = constrain(integral[w] + error * dt, -15.f, 15.f);
            duty[w] = sign * constrain(int(u), MinPower, MaxPower);
            stuck[w] = abs(duty[w]) > 3000 && fabsf(rpm) < 2 ? stuck[w] + 1 : 0;
            if (stuck[w] * PeriodUs > 300000)
                return fail("a wheel stalled");
        }
        _distance = sign * centre;
        // Braked wheels run on for about 40 ms worth of travel.
        if (ending && centre + (speed[0] + speed[1]) / 2 / rpmPerSpeed * 0.04f >= curve.dist)
            break;
        if (t > curve.total() + 1)
            return fail("did not reach the distance in time");
        if (!power(duty[0], duty[1]))
            return fail("the motor controller does not answer");
    }
    if (!waitStill() || !readWheels(now))
        return fail("the motor controller does not answer");
    _distance = sign * (counts(0) * scale[0] + counts(1) * scale[1]) * mmPerCount / 2;
    return true;
}
