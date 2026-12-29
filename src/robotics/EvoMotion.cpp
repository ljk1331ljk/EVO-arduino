#include "EvoMotion.h"

namespace
{
    // Shared by every robot. Lengths are mm at the wheel and position gains are
    // per second, so they do not depend on the robot's size. Tuned on a 64 mm
    // wheel, 124 mm robot.
    constexpr float SpeedP = 20, SpeedI = 100;                // power per rpm, per rpm*s
    constexpr float AlongP = 6;                               // 1/s, along the path
    constexpr float SideP = 28, SideI = 200, SideD = 0.08f;   // 1/s, 1/s^2, s, keeps the wheels in step
    constexpr float AimSpeed = 100;                           // mm/s, drive() turns back to the heading
    constexpr float HoldP = 10;                               // 1/s
    constexpr float LaunchSpeed = 60;                         // mm/s, joins the profile here
    constexpr float RunOn = 0.04f;                            // s, travel after braking starts
    constexpr float KickRate = 8000;                          // power per second while stuck
    constexpr int MaxPower = 4000, BackPower = 600;           // little reverse power slows a wheel
    constexpr int HoldPower = 2500;
    constexpr int StillTicks = 5;
    constexpr float GyroDelay = 0.015f;                       // s, from a rotation to its reading
    constexpr float GyroBlend = 0.1f, GyroBlendStill = 0.03f; // s, how fast the gyro corrects the encoders
    constexpr uint32_t GyroTimeout = 500000;                  // us. A screen update may delay readings by 0.1 s

    EvoX1EV2 *board = nullptr;
    EvoMotionGroup *owner[EVO_MOTOR_PORTS] = {};
    SemaphoreHandle_t mutex = nullptr;
    TaskHandle_t handle = nullptr;
    int32_t latest[EVO_MOTOR_PORTS];
    volatile uint32_t latestUs = 0;
    volatile bool haveLatest = false;
    uint32_t seenStops = 0;
    int failures = 0;

    const char NoAnswer[] = "the motor controller does not answer";
    const char NoGyro[] = "the gyro does not answer";

    float slew(float now, float goal, const EvoMotionGroup::Limits &limits, float dt)
    {
        bool slowing = now * goal < 0 || fabsf(goal) < fabsf(now);
        float step = (slowing ? limits.decel : limits.accel) * dt;
        return now + constrain(goal - now, -step, step);
    }
}

// ---------------------------------------------------------------- S-curve

void EvoSCurve::shape(float accel, float decel)
{
    up = 1.5f * v / accel;
    down = 1.5f * v / decel;
}

EvoSCurve EvoSCurve::overDistance(float distance, float topSpeed, float accel, float decel)
{
    EvoSCurve c;
    c.dist = distance;
    c.v = fminf(topSpeed, sqrtf(distance / (0.75f * (1 / accel + 1 / decel))));
    c.shape(accel, decel);
    c.cruise = fmaxf(0, distance / c.v - (c.up + c.down) / 2);
    return c;
}

EvoSCurve EvoSCurve::overTime(float seconds, float topSpeed, float accel, float decel)
{
    EvoSCurve c;
    c.v = fminf(topSpeed, seconds / (1.5f * (1 / accel + 1 / decel)));
    c.shape(accel, decel);
    c.cruise = fmaxf(0, seconds - c.up - c.down);
    c.dist = c.v * (c.cruise + (c.up + c.down) / 2);
    return c;
}

void EvoSCurve::at(float t, float &x, float &speed, float &accel) const
{
    if (t < up)
    {
        float u = t / up;
        x = v * up * (u * u * u - u * u * u * u / 2);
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
        x = dist - v * down * (u * u * u - u * u * u * u / 2);
        speed = v * u * u * (3 - 2 * u);
        accel = -v * 6 * u * (1 - u) / down;
    }
    else
    {
        x = dist;
        speed = accel = 0;
    }
}

// ---------------------------------------------------------------- one motor

void EvoWheel::reset() { rpm = speed = shown = integral = stuckFor = limitFor = 0; }

void EvoWheel::measure(uint32_t count, float dt)
{
    rpm = static_cast<int32_t>(count - last) * 60.f / (motor->getCountPerRevolution() * dt);
    last = count;
    speed += dt / (0.015f + dt) * (rpm - speed);
    shown += dt / (0.05f + dt) * (rpm - shown);
}

int32_t EvoWheel::control(const EvoMotorProfile &profile, float goal, float accel, float dt, int limit)
{
    // A wheel that should turn but does not gets more and more power, so it
    // breaks away, or reaches the limit and counts as stalled.
    stuckFor = fabsf(goal) >= 5 && fabsf(rpm) < 2 ? stuckFor + dt : 0;
    const float kick = KickRate * fmaxf(0, stuckFor - 0.02f);
    const float error = goal - speed;
    const float u = profile.offset * constrain(goal / 10, -1.f, 1.f) + profile.perRpm * goal + profile.perAccel * accel +
                    SpeedP * error + SpeedI * integral + (goal < 0 ? -kick : kick);
    const int high = goal >= 0 ? limit : min(BackPower, limit), low = goal <= 0 ? -limit : -min(BackPower, limit);
    if (u > low && u < high)
        integral = constrain(integral + error * dt, -15.f, 15.f);
    duty = constrain(int(u), low, high);
    limitFor = abs(duty) >= limit * 95 / 100 && fabsf(rpm) < 2 ? limitFor + dt : 0;
    return duty;
}

// ---------------------------------------------------------------- commands

EvoMotionGroup::~EvoMotionGroup()
{
    if (_ready)
        EvoMotionEngine::drop(this);
}

void EvoMotionGroup::setRobot(float diameter, float spacing, float trim)
{
    _mmPerCount = PI * diameter / _wheels[0].motor->getCountPerRevolution();
    _rpmPerSpeed = 60 / (PI * diameter);
    _sideMax = spacing / 2 * DEG_TO_RAD;
    _scale[0] = 1 + trim / 2;
    _scale[1] = 1 - trim / 2;
}

bool EvoMotionGroup::fail(const char *reason)
{
    _error = reason;
    return false;
}

bool EvoMotionGroup::begin()
{
    if (active())
        return fail("a move is running");
    _ready = false;
    EvoMotor &first = *_wheels[0].motor;
    EvoX1EV2 *b = first._board;
    if (!b)
        return fail("call begin() on the board first");
    for (int w = 0; w < _count; ++w)
    {
        EvoMotor &m = *_wheels[w].motor;
        if (m._board != b)
            return fail("call begin() on the board first");
        if (m._remotePort < 1 || m._remotePort > EVO_MOTOR_PORTS || (w && m._remotePort == first._remotePort))
            return fail("the motors need different motor ports");
        if (m._motorType != first._motorType || m._countPerRevolution != first._countPerRevolution)
            return fail("both motors must be the same type");
        if (m._countPerRevolution <= 0)
            return fail("the motors need encoders");
    }
    if (!customProfile && !evoMotorProfile(first._motorType, profile))
        return fail("no profile for this motor type: use set_profile()");
    if (!(profile.perRpm > 0) || !(profile.offset >= 0) || !(profile.perAccel >= 0))
        return fail("the motor profile is not valid");
    const char *why = "";
    if (!EvoMotionEngine::start(b, why))
        return fail(why);
    int32_t counts[6];
    if (!b->motorCounts(counts))
        return fail(NoAnswer);
    for (int w = 0; w < _count; ++w)
    {
        EvoMotor &m = *_wheels[w].motor;
        uint32_t raw = static_cast<uint32_t>(counts[m._remotePort - 1]);
        _wheels[w].zero = _wheels[w].last = m._remoteEncoderFlip ? 0u - raw : raw;
    }
    _error = "";
    return _ready = true;
}

uint8_t EvoMotionGroup::mask() const
{
    uint8_t bits = 0;
    for (int w = 0; w < _count; ++w)
        bits |= 1u << (_wheels[w].motor->_remotePort - 1);
    return bits;
}

// The caller holds the lock and has filled in the command.
bool EvoMotionGroup::submit(State state, bool pending, bool wait)
{
    if (state != Velocity || _state != Velocity)
        resetSide();
    if (!active())
    {
        _fresh = true;
        _quiet = 0;
    }
    _pending = pending;
    _landing = false;
    _done = !pending && !_untilStalled;
    _ok = true;
    _error = "";
    _state = state;
    EvoMotionEngine::unlock();
    EvoMotionEngine::wake();
    if (!wait)
        return true;
    while (!_done)
        delay(1);
    return _ok;
}

bool EvoMotionGroup::accept(const Request &request, bool wait)
{
    if (!_ready && !begin())
        return false;
    const Limits &l = request.limits;
    if (!(l.speed >= 1 && l.speed <= 5000) || !(l.accel >= 10 && l.accel <= 50000) || !(l.decel >= 10 && l.decel <= 50000))
        return fail("speed, acceleration or deceleration is out of range");
    if (!(fabs(request.c) <= 100000) || !(fabs(request.h) <= 100000))
        return fail("the distance or angle is too large");
    for (int w = 0; w < _count; ++w)
        _wheels[w].motor->pauseMotorTask();
    double c, h;
    if (!position(c, h))
        return fail(NoAnswer);
    if (!EvoMotionEngine::lock())
        return fail(NoAnswer);
    EvoMotionEngine::claim(this, mask());
    interrupted();
    const State was = _state;
    // Continue from the held target, so that small errors do not add up.
    _carry = was == Hold && fabs(_targetC - c) < 5 && fabs(_targetH - h) < 5;
    _baseC = _carry ? _targetC : c;
    _baseH = _carry ? _targetH : h;
    if (_gyro)
    {
        if (_aimed)
            _baseH = _aimH;
        _aimH = request.absoluteTurn ? request.h : request.seconds > 0 ? _baseH : _baseH + request.h;
        _turning = request.absoluteTurn || (request.h && !(request.seconds > 0));
        _aimed = true;
    }
    else
        _linedUp = nullptr;
    _request = request;
    _untilStalled = false;
    _limit = MaxPower;
    const bool moving = was == Velocity || was == Run || was == Launch;
    if (moving)
    {
        // Slow down first. The new move still counts from here.
        if (was != Velocity)
        {
            velocity(_speedC, _speedH);
            _smoothC = _speedC;
            _smoothH = _speedH;
            _refC = c;
            _refH = h;
        }
        _goalC = _goalH = 0;
        _slewC = _slewH = {l.speed, l.accel, l.decel};
    }
    return submit(moving ? Velocity : Settle, true, wait);
}

bool EvoMotionGroup::move(float c, float h, const Limits &limits, MotorStop then, bool wait)
{
    return accept({c, h, 0, limits, then, false, false}, wait);
}

bool EvoMotionGroup::turnTo(double h, const Limits &limits, MotorStop then, bool wait)
{
    return accept({0, h, 0, limits, then, false, true}, wait);
}

bool EvoMotionGroup::moveTo(double c, const Limits &limits, MotorStop then, bool wait)
{
    return accept({c, 0, 0, limits, then, true, false}, wait);
}

bool EvoMotionGroup::moveFor(float seconds, float direction, const Limits &limits, MotorStop then, bool wait)
{
    if (!(seconds >= 0.05f && seconds <= 86400))
        return fail("the time is out of range");
    return accept({direction, 0, seconds, limits, then, false, false}, wait);
}

bool EvoMotionGroup::drive(float c, float h, const Limits &straight, const Limits &turn)
{
    if (!_ready && !begin())
        return false;
    if (!(fabsf(c) <= 10000) || !(fabsf(h) <= 10000))
        return fail("the speed is out of range");
    if (_state != Velocity)
        for (int w = 0; w < _count; ++w)
            _wheels[w].motor->pauseMotorTask();
    double nowC = 0, nowH = 0;
    if (_state != Velocity && !position(nowC, nowH))
        return fail(NoAnswer);
    if (!EvoMotionEngine::lock())
        return fail(NoAnswer);
    EvoMotionEngine::claim(this, mask());
    interrupted();
    if (h)
        _aimed = false;
    if (!_gyro)
        _linedUp = nullptr;
    // Slow both parts down equally if a wheel would be too fast.
    const float fast = (fabsf(c) + fabsf(h)) / fastest(), ratio = fast > 1 ? 1 / fast : 1;
    if (_state != Velocity)
    {
        if (_state == Run || _state == Launch)
            velocity(_speedC, _speedH);
        else
            _speedC = _speedH = 0;
        _smoothC = _speedC;
        _smoothH = _speedH;
        _refC = nowC;
        _refH = nowH;
    }
    if (_gyro && !h && !_aimed && _state != Velocity)
    {
        _aimH = nowH;
        _aimed = true;
        _turning = false;
    }
    _goalC = c * ratio;
    _goalH = h * ratio;
    _slewC = straight;
    _slewH = turn;
    _limit = MaxPower;
    _untilStalled = false;
    return submit(Velocity, false, false);
}

bool EvoMotionGroup::driveUntilStalled(float c, const Limits &limits, MotorStop then, int powerLimit)
{
    if (!drive(c, 0, limits, limits) || !EvoMotionEngine::lock())
        return false;
    _limit = constrain(powerLimit, 100, MaxPower);
    _request.then = then;
    _untilStalled = true;
    return submit(Velocity, false, true);
}

bool EvoMotionGroup::track(double c, float speed)
{
    if (!_ready && !begin())
        return false;
    if (!(fabs(c) <= 100000))
        return fail("the angle is too large");
    if (_state != Hold)
        for (int w = 0; w < _count; ++w)
            _wheels[w].motor->pauseMotorTask();
    if (!EvoMotionEngine::lock())
        return fail(NoAnswer);
    EvoMotionEngine::claim(this, mask());
    _targetC = c;
    _targetH = 0;
    _trackSpeed = fminf(speed, fastest());
    _untilStalled = false;
    return submit(Hold, false, false);
}

bool EvoMotionGroup::power(int duty)
{
    if (!_ready && !begin())
        return false;
    if (_state != Power)
        for (int w = 0; w < _count; ++w)
            _wheels[w].motor->pauseMotorTask();
    if (!EvoMotionEngine::lock())
        return fail(NoAnswer);
    EvoMotionEngine::claim(this, mask());
    movedByOthers();
    _duty = constrain(duty, -4095, 4095);
    _untilStalled = false;
    return submit(Power, false, false);
}

bool EvoMotionGroup::halt(MotorStop how)
{
    if (!_ready && !begin())
        return false;
    for (int w = 0; w < _count; ++w)
        _wheels[w].motor->pauseMotorTask();
    double c, h;
    if (!position(c, h))
        return fail(NoAnswer);
    if (!EvoMotionEngine::lock())
        return fail(NoAnswer);
    EvoMotionEngine::claim(this, mask());
    const bool unfinished = !_done;
    interrupted();
    _untilStalled = false;
    if (how == HOLD)
    {
        _targetC = c;
        _targetH = h;
        _trackSpeed = 0;
    }
    _duty = how == COAST ? 0 : EVO_DUTY_BRAKE;
    submit(how == HOLD ? Hold : Release, false, false);
    if (unfinished)
    {
        // Another task may be waiting for the move.
        _ok = false;
        _error = "stopped";
    }
    return true;
}

// ---------------------------------------------------------------- measuring

bool EvoMotionGroup::position(double &c, double &h)
{
    int32_t counts[6];
    if (!_ready || !EvoMotionEngine::counts(counts))
        return false;
    double travel[2] = {0, 0};
    for (int w = 0; w < _count; ++w)
    {
        EvoMotor &m = *_wheels[w].motor;
        uint32_t raw = static_cast<uint32_t>(counts[m._remotePort - 1]);
        if (m._remoteEncoderFlip)
            raw = 0u - raw;
        travel[w] = static_cast<double>(static_cast<int32_t>(raw - _wheels[w].zero)) * _mmPerCount * _scale[w];
    }
    if (_count == 1)
        travel[1] = travel[0];
    c = (travel[0] + travel[1]) / 2;
    h = (travel[0] - travel[1]) / 2;
    // While idle nobody updates _shift, but the robot may be turned by hand.
    double degrees;
    uint32_t us;
    EvoHeading *gyro = _gyro;
    if (gyro && !active() && gyro->latestHeading(degrees, us))
        h = degrees * _sideMax - _gyroZero;
    else
        h += _shift;
    return true;
}

bool EvoMotionGroup::useGyro(EvoHeading *gyro)
{
    if (_count != 2 || !halt(COAST))
        return false;
    for (uint32_t start = millis(); active() && millis() - start < 200;)
        delay(1);
    double c, h, degrees = 0;
    uint32_t us;
    if (active() || !position(c, h))
        return fail(NoAnswer);
    // A gyro that restarted has lost its heading.
    const bool known = gyro && gyro == _linedUp && gyro->latestHeading(degrees, us);
    if (gyro && (!gyro->startHeading() || !gyro->latestHeading(degrees, us)))
        return fail(NoGyro);
    if (!EvoMotionEngine::lock())
        return fail(NoAnswer);
    _gyro = nullptr;
    EvoMotionEngine::unlock();
    double wheelsC, wheelsH;
    if (!position(wheelsC, wheelsH))
        return fail(NoAnswer);
    _shift += h - wheelsH;
    if (gyro && !known)
    {
        // Continue from the present heading.
        _gyroZero = degrees * _sideMax - h;
        _linedUp = gyro;
        _aimed = false;
    }
    _gyro = gyro;
    return true;
}

void EvoMotionGroup::dropAim() { _aimed = false; }

bool EvoMotionGroup::aimHere(double &h)
{
    double c;
    if (!position(c, h) || !EvoMotionEngine::lock())
        return fail(NoAnswer);
    _aimH = h;
    _aimed = true;
    _turning = false;
    EvoMotionEngine::unlock();
    return true;
}

// Called with the lock held when a move may end early. The robot should not
// finish a turn that was broken off, but a straight still has its heading.
void EvoMotionGroup::interrupted()
{
    if (!_done && _turning)
        _aimed = false;
}

// The motors were or will be moved without this controller steering.
void EvoMotionGroup::movedByOthers()
{
    _aimed = false;
    if (!_gyro)
        _linedUp = nullptr;
}

// Returns why the gyro cannot be used, or nullptr.
const char *EvoMotionGroup::mergeGyro(double encoderH, uint32_t now, float dt)
{
    double degrees;
    uint32_t us;
    if (!_gyro->latestHeading(degrees, us) || int32_t(now - us) > int32_t(GyroTimeout))
        return NoGyro;
    if (us != _gyroUs || _fresh)
    {
        _gyroUs = us;
        // Compare with where the encoders were when the gyro measured.
        const float rate = (_wheels[0].shown - _wheels[1].shown) / 2 / _rpmPerSpeed;
        const float age = constrain(int32_t(now - us) * 1e-6f, 0.f, 0.2f) + GyroDelay;
        const double shift = degrees * _sideMax - _gyroZero - (encoderH - (_fresh ? 0 : rate * age));
        if (_fresh)
        {
            _shift = _slowShift = shift;
            _slowH = encoderH;
        }
        else
            _shift += dt / ((_quiet ? GyroBlendStill : GyroBlend) + dt) * (shift - _shift);
    }
    const float slow = dt / (2 + dt);
    _slowShift += slow * (_shift - _slowShift);
    _slowH += slow * (encoderH - _slowH);
    // A gyro that is upside down or stuck would make the robot spin.
    if (fabs(_shift - _slowShift) > 20 * _sideMax + 0.5 * fabs(encoderH - _slowH))
        return "the gyro and the wheels disagree: mount the gyro flat, with its top up";
    return nullptr;
}

void EvoMotionGroup::velocity(float &c, float &h) const
{
    if (!active() || !(_rpmPerSpeed > 0))
    {
        c = h = 0;
        return;
    }
    const float left = _wheels[0].shown / _rpmPerSpeed, right = _count == 2 ? _wheels[1].shown / _rpmPerSpeed : left;
    c = (left + right) / 2;
    h = (left - right) / 2;
}

bool EvoMotionGroup::stalled() const
{
    if (_state != Velocity && _state != Run && _state != Hold)
        return false;
    for (int w = 0; w < _count; ++w)
        if (_wheels[w].limitFor >= 0.2f)
            return true;
    return false;
}

// Keeps some power in reserve for steering and acceleration.
float EvoMotionGroup::fastest() const { return 0.85f * (MaxPower - profile.offset) / profile.perRpm / _rpmPerSpeed; }

// ---------------------------------------------------------------- control, called with the lock held

uint32_t EvoMotionGroup::period() const
{
    if (_state == Launch)
        return 4000; // react quickly when a wheel breaks away
    if (_state == Hold && !_landing && !_correcting[0] && !_correcting[1] && !_trackSpeed)
        return 25000;
    return 10000;
}

void EvoMotionGroup::cancel(const char *reason)
{
    interrupted();
    _state = Idle;
    _pending = _landing = false;
    _carry = false;
    if (!_done)
    {
        _error = reason;
        _ok = false;
        _done = true;
    }
}

void EvoMotionGroup::finish(bool ok, const char *reason, MotorStop then)
{
    if (!ok)
    {
        interrupted();
        then = BRAKE;
    }
    _pending = _untilStalled = _landing = false;
    _trackSpeed = 0;
    if (then == HOLD)
        _state = Hold;
    else
    {
        _duty = then == COAST ? 0 : EVO_DUTY_BRAKE;
        _state = Release;
    }
    _error = reason;
    _ok = ok;
    _done = true;
}

// Holds the two directions of travel together, or the wheels in step.
float EvoMotionGroup::side(float error, float dt)
{
    _sideRate += dt / (0.03f + dt) * ((error - _sideLast) / dt - _sideRate);
    _sideLast = error;
    _sideSum = constrain(_sideSum + dt * error, -_sideMax, _sideMax);
    return SideP * error + SideI * _sideSum + SideP * SideD * _sideRate;
}

// The wheels are still: work out the path.
void EvoMotionGroup::beginMove()
{
    const Request &r = _request;
    _pending = false;
    float distance;
    _refC = _baseC;
    _refH = _baseH;
    if (r.seconds > 0)
    {
        _kc = r.c < 0 ? -1 : 1;
        _kh = 0;
        _refC = _nowC;
        _curve = EvoSCurve::overTime(r.seconds, fminf(r.limits.speed, fastest()), r.limits.accel, r.limits.decel);
        distance = _curve.dist;
    }
    else
    {
        double c = r.absolute ? r.c - _baseC : r.c, h = r.absoluteTurn ? r.h - _baseH : r.h;
        if (fabs(h) < 1e-6 || fabs(c) < 1e-6)
        {
            // Straight or turn: count from where the command was given, even if
            // the robot rolled on while it slowed down for this move.
            if (!_carry)
            {
                if (fabs(c) >= 1e-6 || r.absolute) { c += _baseC - _nowC; _refC = _nowC; }
                else { h += _baseH - _nowH; _refH = _nowH; _refC = _nowC; }
            }
        }
        else
        {
            _refC = _carry ? _baseC : _nowC;
            _refH = _carry || (_gyro && _aimed) ? _baseH : _nowH;
        }
        distance = fmax(fabs(c), fabs(h));
        _kc = distance > 0 ? c / distance : 1;
        _kh = distance > 0 ? h / distance : 0;
        if (distance >= 0.3f)
            _curve = EvoSCurve::overDistance(distance, fminf(r.limits.speed, fastest() / (fabsf(_kc) + fabsf(_kh))),
                                             r.limits.accel, r.limits.decel);
    }
    _targetC = _refC + _kc * distance;
    _targetH = _refH + _kh * distance;
    if (distance < 0.3f)
        return finish(true, "", r.then);
    _norm = _kc * _kc + _kh * _kh;
    _edge = fminf(LaunchSpeed, _curve.v * 0.5f);
    for (int w = 0; w < 2; ++w)
        _moved[w] = w >= _count || fabsf(w ? _kc - _kh : _kc + _kh) * _edge * _rpmPerSpeed < 3;
    // Position that the start leaves beside the path. It is faded out.
    const float c = _nowC - _refC, h = _nowH - _refH, along = (c * _kc + h * _kh) / _norm;
    _sideC = c - _kc * along;
    _sideH = h - _kh * along;
    for (int w = 0; w < _count; ++w)
        _launchCount[w] = _wheels[w].last;
    _state = Launch;
    _launchUs = _lastUs;
}

// Joins the profile where it is already above the sticking speed.
void EvoMotionGroup::startRun(uint32_t us)
{
    float x, v, a;
    _startTime = 0;
    do
    {
        _startTime += 0.002f;
        _curve.at(_startTime, x, v, a);
    } while (v < _edge && _startTime < _curve.total());
    _offset = ((_nowC - _refC) * _kc + (_nowH - _refH) * _kh) / _norm - x;
    for (int w = 0; w < _count; ++w)
        _wheels[w].reset();
    resetSide();
    _runUs = us;
    _state = Run;
}

void EvoMotionGroup::run(uint32_t us, float dt, int32_t (&out)[2])
{
    const bool timed = _request.seconds > 0;
    const float t = _startTime + (us - _runUs) * 1e-6f;
    float x, v, a;
    _curve.at(t, x, v, a);
    const float fade = constrain(1 - (t - _startTime) / fmaxf(0.1f, _curve.up - _startTime), 0.f, 1.f);
    x = fminf(_curve.dist, x + _offset * fade);

    // Along the path and beside it. Straight: beside is the heading. Turning: it is the centre.
    const float c = _nowC - _refC - _sideC * fade, h = _nowH - _refH - _sideH * fade, length = sqrtf(_norm);
    const float along = (c * _kc + h * _kh) / _norm, beside = (h * _kc - c * _kh) / length;
    const bool ending = t > _curve.up + _curve.cruise;
    const float line = (ending ? fmaxf(v, _edge) : v) + AlongP * constrain(x - along, -15.f, 15.f);
    const float correct = _count == 2 ? -side(beside, dt) : 0;
    const float goC = _kc * line - _kh / length * correct, goH = _kh * line + _kc / length * correct;
    float measured[2] = {0, 0};
    for (int w = 0; w < _count; ++w)
    {
        const float share = w ? _kc - _kh : _kc + _kh, way = share < 0 ? -1 : 1;
        float goal = (w ? goC - goH : goC + goH) * _rpmPerSpeed / _scale[w];
        // Never stop a wheel during a move.
        if (fabsf(share) > 0.02f)
            goal = way * fmaxf(way * goal, 10 * fminf(1, fabsf(share)));
        out[w] = _wheels[w].control(profile, goal, share * a * _rpmPerSpeed, dt, _limit);
        measured[w] = _wheels[w].speed / _rpmPerSpeed;
        if (!timed && _wheels[w].limitFor >= 0.3f)
            return finish(false, "a wheel stalled", BRAKE);
    }
    if (_count == 1)
        measured[1] = measured[0];
    const float speed = ((measured[0] + measured[1]) * _kc + (measured[0] - measured[1]) * _kh) / 2 / _norm;
    if (timed ? t >= _curve.total() : ending && along + speed * RunOn >= _curve.dist)
    {
        if (timed)
        {
            _targetC = _nowC;
            _targetH = _nowH;
        }
        _quiet = 0;
        _state = End;
    }
    else if (!timed && t > _curve.total() + 1)
        finish(false, "did not get there in time", BRAKE);
}

void EvoMotionGroup::velocityStep(float dt, int32_t (&out)[2])
{
    const float beforeC = _smoothC, beforeH = _smoothH, blend = dt / (0.04f + dt);
    _speedC = slew(_speedC, _goalC, _slewC, dt);
    _speedH = slew(_speedH, _goalH, _slewH, dt);
    _smoothC += blend * (_speedC - _smoothC);
    _smoothH += blend * (_speedH - _smoothH);
    if (!_goalC && !_goalH && !_speedC && !_speedH && fabsf(_smoothC) + fabsf(_smoothH) < 5)
    {
        // Stopped: brake, and forget the position error.
        _smoothC = _smoothH = 0;
        _refC = _nowC;
        _refH = _nowH;
        for (int w = 0; w < _count; ++w)
            _wheels[w].integral = _wheels[w].stuckFor = _wheels[w].limitFor = 0;
        resetSide();
        if (_pending)
        {
            _quiet = 0;
            _state = Settle;
        }
        return; // out is already brake
    }
    _refC += _smoothC * dt;
    _refH += _smoothH * dt;
    // Straight on with a gyro: ease back to the heading of the last move.
    if (_gyro && _aimed && !_pending)
        _refH += constrain(_aimH - _refH, -AimSpeed * dt, AimSpeed * dt);
    // Do not store up more than the wheels can catch up with.
    _refC = _nowC + constrain(_refC - _nowC, -15.0, 15.0);
    _refH = _nowH + constrain(_refH - _nowH, -10.0, 10.0);
    const float goC = _smoothC + AlongP * float(_refC - _nowC);
    const float goH = _count == 2 ? _smoothH - side(_nowH - _refH, dt) : 0;
    const float aC = (_smoothC - beforeC) / dt, aH = (_smoothH - beforeH) / dt;
    for (int w = 0; w < _count; ++w)
    {
        out[w] = _wheels[w].control(profile, (w ? goC - goH : goC + goH) * _rpmPerSpeed / _scale[w],
                                    (w ? aC - aH : aC + aH) * _rpmPerSpeed, dt, _limit);
        if (_untilStalled && _wheels[w].limitFor >= 0.2f)
        {
            _targetC = _nowC;
            _targetH = _nowH;
            return finish(true, "", _request.then);
        }
    }
}

// Brakes at the target. Drives back only when pushed away, so that it does not hunt.
void EvoMotionGroup::holdStep(float dt, int32_t (&out)[2])
{
    const float begin = _trackSpeed ? 0.8f : _landing ? 0.6f : 1.7f, end = _trackSpeed ? 0.4f : 0.5f, top = _trackSpeed ? _trackSpeed : 200;
    for (int w = 0; w < _count; ++w)
    {
        const float error = w ? (_targetC - _targetH) - (_nowC - _nowH) : (_targetC + _targetH) - (_nowC + _nowH);
        _correcting[w] = fabsf(error) > (_correcting[w] ? end : begin);
        if (!_correcting[w])
        {
            _wheels[w].integral = _wheels[w].stuckFor = _wheels[w].limitFor = 0;
            continue;
        }
        float goal = constrain(HoldP * error, -top, top) * _rpmPerSpeed;
        if (fabsf(goal) < 5)
            goal = goal < 0 ? -5 : 5;
        out[w] = _wheels[w].control(profile, goal, 0, dt, _trackSpeed ? MaxPower : HoldPower);
    }
    if (_landing && ((!_correcting[0] && !_correcting[1] && _quiet >= (_gyro ? 8 : 2)) || _lastUs - _landUs > 500000))
        finish(true, "", HOLD);
}

void EvoMotionGroup::tick(const int32_t (&counts)[6], int32_t (&duties)[6])
{
    const uint32_t us = micros();
    bool still = true;
    float dt = _fresh ? 0.01f : constrain((us - _lastUs) * 1e-6f, 0.001f, 0.1f);
    _lastUs = us;
    double travel[2] = {0, 0};
    for (int w = 0; w < _count; ++w)
    {
        EvoWheel &wheel = _wheels[w];
        uint32_t raw = static_cast<uint32_t>(counts[wheel.motor->_remotePort - 1]);
        if (wheel.motor->_remoteEncoderFlip)
            raw = 0u - raw;
        if (_fresh)
        {
            wheel.reset();
            wheel.last = raw;
            _correcting[w] = false;
        }
        still &= raw == wheel.last;
        wheel.measure(raw, dt);
        travel[w] = static_cast<double>(static_cast<int32_t>(raw - wheel.zero)) * _mmPerCount * _scale[w];
    }
    if (_count == 1)
        travel[1] = travel[0];
    _nowC = (travel[0] + travel[1]) / 2;
    _nowH = (travel[0] - travel[1]) / 2;
    _quiet = still && !_fresh ? _quiet + 1 : 0;
    const char *problem = _gyro ? mergeGyro(_nowH, us, dt) : nullptr;
    _nowH += _shift;
    _fresh = false;
    if (problem && _state != Release && _state != Power)
        finish(false, problem, BRAKE);

    int32_t out[2] = {EVO_DUTY_BRAKE, EVO_DUTY_BRAKE};
    if (_state == Settle && _quiet >= StillTicks)
        beginMove();
    if (_state == Launch)
    {
        const float ms = (us - _launchUs) * 1e-3f;
        bool all = true;
        for (int w = 0; w < _count; ++w)
        {
            const float share = w ? _kc - _kh : _kc + _kh;
            const int way = share < 0 ? -1 : 1;
            if (!_moved[w])
            {
                _moved[w] = way * static_cast<int32_t>(_wheels[w].last - _launchCount[w]) >= 4;
            }
            all &= _moved[w];
            if (_moved[w])
            {
                const float rpm = fabsf(share) * _edge * _rpmPerSpeed;
                if (rpm >= 3)
                    out[w] = way * int(profile.offset + profile.perRpm * rpm);
            }
            else
                out[w] = way * min(3900, int(profile.offset * 1.5f) + int(ms * KickRate / 1000));
        }
        if (all)
            startRun(us);
        else if (ms > 500 && _request.seconds > 0)
        {
            // A timed move may push against something.
            startRun(us);
            _startTime = fmaxf(_startTime, ms / 1000);
        }
        else if (ms > 500)
            finish(false, "a wheel did not start: check the motor, its flip setting and its encoder", BRAKE);
    }
    else if (_state == Run)
        run(us, dt, out);
    else if (_state == Velocity)
        velocityStep(dt, out);
    else if (_state == End && _quiet >= StillTicks)
    {
        if (_request.then == HOLD && _request.seconds <= 0)
        {
            _trackSpeed = 0;
            _landing = true;
            _landUs = us;
            _state = Hold;
        }
        else
            finish(true, "", _request.then);
    }
    else if (_state == Hold)
        holdStep(dt, out);
    else if (_state == Power)
        out[0] = out[1] = _duty;

    if (_state == End)
        out[0] = out[1] = EVO_DUTY_BRAKE;
    if (_state == Release)
    {
        out[0] = out[1] = _duty;
        _state = Idle;
    }
    for (int w = 0; w < _count; ++w)
    {
        EvoMotor &m = *_wheels[w].motor;
        duties[m._remotePort - 1] = out[w] == EVO_DUTY_BRAKE ? out[w] : (m._motorFlip ? -out[w] : out[w]);
    }
}

// ---------------------------------------------------------------- engine

bool EvoMotionEngine::start(EvoX1EV2 *b, const char *&error)
{
    if (!mutex)
        mutex = xSemaphoreCreateMutex();
    if (!mutex || !lock())
    {
        error = "not enough memory";
        return false;
    }
    error = "";
    bool running = false;
    for (auto *group : owner)
        running |= group && group->active();
    if (running && b != board)
        error = "another board is in use";
    else if (!b->connected())
        error = NoAnswer;
    else if (!b->supportsSlowDecay() || !b->supportsMotorBatch())
        error = "needs RP2354B firmware 1.3 or newer";
    else if (!b->motorSlowDecay(true))
        error = NoAnswer;
    else
    {
        if (!running)
        {
            board = b;
            haveLatest = false;
            seenStops = b->_stops;
        }
        // Above user programs, which would otherwise delay the 100 Hz loop.
        if (!handle && xTaskCreatePinnedToCore(task, "Evo motion", 6144, nullptr, 10, &handle, 1) != pdPASS)
        {
            handle = nullptr;
            error = "not enough memory";
        }
    }
    unlock();
    return !*error;
}

bool EvoMotionEngine::lock() { return mutex && xSemaphoreTake(mutex, pdMS_TO_TICKS(3000)) == pdTRUE; }
void EvoMotionEngine::unlock() { xSemaphoreGive(mutex); }
void EvoMotionEngine::wake() { if (handle) xTaskNotifyGive(handle); }

void EvoMotionEngine::claim(EvoMotionGroup *group, uint8_t mask)
{
    for (int i = 0; i < EVO_MOTOR_PORTS; ++i)
    {
        EvoMotionGroup *other = owner[i];
        if (!(mask & (1u << i)) || other == group)
            continue;
        if (other)
        {
            // Its other motor may not run on alone.
            const bool was = other->active();
            other->cancel("another command took over");
            other->movedByOthers();
            for (int j = 0; j < EVO_MOTOR_PORTS; ++j)
                if (owner[j] == other)
                {
                    owner[j] = nullptr;
                    if (was && !(mask & (1u << j)))
                        board->motorPower(j + 1, 0);
                }
        }
        owner[i] = group;
    }
}

void EvoMotionEngine::release(EvoX1EV2 *b, uint8_t port)
{
    if (b != board || port < 1 || port > EVO_MOTOR_PORTS || !owner[port - 1] || !lock())
        return;
    if (owner[port - 1])
        claim(nullptr, 1u << (port - 1));
    unlock();
}

void EvoMotionEngine::drop(EvoMotionGroup *group)
{
    if (!lock())
        return;
    for (int i = 0; i < EVO_MOTOR_PORTS; ++i)
        if (owner[i] == group)
        {
            if (group->active())
                board->motorPower(i + 1, 0);
            owner[i] = nullptr;
        }
    unlock();
}

void EvoMotionEngine::cancelAll(const char *reason)
{
    for (auto *&group : owner)
    {
        if (group)
        {
            // From here on plain motor commands may move them unnoticed.
            group->cancel(reason);
            group->movedByOthers();
        }
        group = nullptr;
    }
}

// Uses the last control cycle while the controller runs, so that reading a
// sensor in a loop does not slow it down.
bool EvoMotionEngine::counts(int32_t (&out)[6])
{
    if (haveLatest && lock())
    {
        const bool good = haveLatest && micros() - latestUs < 30000;
        if (good)
            memcpy(out, latest, sizeof latest);
        unlock();
        if (good)
            return true;
    }
    return board && board->motorCounts(out);
}

uint32_t EvoMotionEngine::step()
{
    int32_t now[6], duties[6] = {0}, after[6];
    bool ok = board->motorCounts(now);
    if (!lock())
        return 10000;
    uint32_t next = 0;
    uint8_t mask = 0;
    if (board->_stops != seenStops)
    {
        // Someone called stopAll().
        seenStops = board->_stops;
        cancelAll("stopped");
    }
    // Counts jump when the motor controller restarted. Never act on that.
    if (ok && haveLatest)
        for (int i = 0; i < 6; ++i)
            if (owner[i] && micros() - latestUs < 100000 && abs(int32_t(uint32_t(now[i]) - uint32_t(latest[i]))) > 2000)
            {
                board->stopAll();
                for (auto *group : owner)
                    if (group)
                        group->_ready = false;
                cancelAll("the motor controller restarted");
                seenStops = board->_stops;
                break;
            }
    if (ok)
    {
        memcpy(latest, now, sizeof latest);
        latestUs = micros();
        haveLatest = true;
        for (int i = 0; i < 6; ++i)
        {
            EvoMotionGroup *group = owner[i];
            if (!group || !group->active() || (mask & (1u << i)))
                continue;
            mask |= group->mask();
            group->tick(now, duties);
        }
        if (mask)
            ok = board->motorBatch(mask, duties, after);
    }
    failures = ok ? 0 : failures + 1;
    if (failures >= 3)
    {
        // The controller stops the motors by itself after 0.5 s.
        board->stopAll();
        seenStops = board->_stops;
        cancelAll(NoAnswer);
        failures = 0;
    }
    for (auto *group : owner)
        if (group && group->active() && (!next || group->period() < next))
            next = group->period();
    if (!next)
        haveLatest = false;
    unlock();
    return next;
}

void EvoMotionEngine::task(void *)
{
    uint32_t next = micros(), period = 0;
    for (;;)
    {
        if (!period)
        {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            next = micros();
        }
        else
        {
            // A new command does not wait for a slow holding cycle.
            next += period;
            if (int32_t(micros() - next) > 2500)
                next = micros(); // running late: do not try to catch up
            do
            {
                if (period > 10000 && ulTaskNotifyTake(pdTRUE, 1))
                {
                    next = micros();
                    break;
                }
                if (period <= 10000)
                    delay(1);
            } while (int32_t(micros() - next) < 0);
        }
        period = step();
    }
}
