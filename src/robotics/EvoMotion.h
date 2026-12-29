/**
 * @file EvoMotion.h
 * @brief Internal 100 Hz controller behind the speed-controlled moves of EvoMotor and EvoMotorPair.
 */

#ifndef EVO_MOTION_H
#define EVO_MOTION_H

#include "../motors/EvoMotor.h"
#include "../motors/EvoMotorProfile.h"

/// @cond INTERNAL

/**
 * @brief Finds the built-in profile of a motor type. To add a motor type,
 * define its profile in EvoMotorProfile.h and add a case here.
 * @return true if the type has been profiled.
 */
inline bool evoMotorProfile(MotorType type, EvoMotorProfile &profile)
{
    switch (type)
    {
    case EVOMotor300:
        profile = EVOMotor300Profile;
        return true;
    case EVOMotor200:
        profile = EVOMotor200Profile;
        return true;
    default:
        return false;
    }
}

/** A gyro that measures in the background, so that the controller never waits for it. */
class EvoHeading
{
public:
    virtual bool startHeading() = 0;
    /** Newest angle in degrees, clockwise positive, without wrapping, and its micros(). False if the gyro failed. */
    virtual bool latestHeading(double &degrees, uint32_t &us) = 0;

protected:
    ~EvoHeading() = default;
};

/** Speed rises on a smoothstep, cruises, and falls on a smoothstep. */
struct EvoSCurve
{
    float dist = 0, v = 1, up = 0, down = 0, cruise = 0;
    static EvoSCurve overDistance(float distance, float topSpeed, float accel, float decel);
    static EvoSCurve overTime(float seconds, float topSpeed, float accel, float decel);
    float total() const { return up + cruise + down; }
    void at(float t, float &x, float &speed, float &accel) const;

private:
    void shape(float accel, float decel);
};

/** Speed controller of one motor. Positive is forward for the robot. */
struct EvoWheel
{
    EvoMotor *motor = nullptr;
    uint32_t zero = 0, last = 0;
    float rpm = 0, speed = 0, shown = 0, integral = 0, stuckFor = 0, limitFor = 0;
    int32_t duty = 0;
    void reset();
    void measure(uint32_t count, float dt);
    int32_t control(const EvoMotorProfile &profile, float goalRpm, float accel, float dt, int limit);
};

/**
 * One motor, or two motors that move together. Lengths are mm at the wheel.
 * c is the travel of the centre and h half the lead of the left wheel, so
 * left = c + h and right = c - h. A single motor only uses c.
 */
class EvoMotionGroup
{
public:
    struct Limits
    {
        float speed, accel, decel;
    };

    EvoMotionGroup(EvoMotor *first, EvoMotor *second) { _wheels[0].motor = first; _wheels[1].motor = second; _count = second ? 2 : 1; }
    ~EvoMotionGroup();

    EvoMotorProfile profile{};
    bool customProfile = false;

    /** Spacing is only used with two wheels. Call while idle: it scales the measured travel. */
    void setRobot(float diameter, float spacing, float trim);
    bool begin();
    bool ready() const { return _ready; }
    /**
     * Takes the heading from a gyro, or from the wheels again with nullptr. Stops the robot. The gyro is lined up
     * with the present heading, unless it was in use before and nothing moved without it since.
     */
    bool useGyro(EvoHeading *gyro);
    bool usesGyro() const { return _gyro; }
    /** With a gyro: the next move starts from the heading the robot then has. */
    void dropAim();
    /** With a gyro: aims at the present heading, and returns it. */
    bool aimHere(double &h);

    /** Moves along c and h together. When only one of them is used, it is measured from where the command was given. */
    bool move(float c, float h, const Limits &limits, MotorStop then, bool wait);
    bool moveTo(double c, const Limits &limits, MotorStop then, bool wait);
    bool turnTo(double h, const Limits &limits, MotorStop then, bool wait);
    bool moveFor(float seconds, float direction, const Limits &limits, MotorStop then, bool wait);
    /** Keeps going until the next command. */
    bool drive(float c, float h, const Limits &straight, const Limits &turn);
    bool driveUntilStalled(float c, const Limits &limits, MotorStop then, int powerLimit);
    bool track(double c, float speed);
    bool power(int duty);
    bool halt(MotorStop how);

    bool position(double &c, double &h);
    /** Encoder reading of a motor at which this group measures 0. */
    uint32_t zeroCount(int wheel = 0) const { return _wheels[wheel].zero; }
    void velocity(float &c, float &h) const;
    bool active() const { return _state != Idle; }
    bool done() const { return _done; }
    bool stalled() const;
    float plannedSpeed() const { return _curve.v; }
    const char *error() const { return _error; }
    bool fail(const char *reason);

private:
    friend class EvoMotionEngine;
    enum State
    {
        Idle,
        Velocity, // follow a speed, or slow down before a pending move
        Settle,   // brake until still, then start the pending move
        Launch,   // raise the power until both wheels break away
        Run,      // follow the S-curve
        End,      // brake until still, then finish
        Hold,     // stay at the target
        Power,    // fixed duty
        Release   // write one last coast or brake
    };
    struct Request
    {
        double c, h;
        float seconds;
        Limits limits;
        MotorStop then;
        bool absolute, absoluteTurn;
    };

    EvoWheel _wheels[2];
    int _count;
    float _mmPerCount = 0, _rpmPerSpeed = 0, _scale[2] = {1, 1};
    volatile bool _ready = false, _done = true, _ok = true;
    const char *_error = "";
    volatile State _state = Idle;

    Request _request{};
    bool _pending = false, _carry = false, _fresh = false, _untilStalled = false;
    int _quiet = 0, _limit = 0, _duty = 0;
    uint32_t _lastUs = 0, _launchUs = 0, _runUs = 0;
    double _baseC = 0, _baseH = 0;       // where the pending move was given
    double _targetC = 0, _targetH = 0;   // where the move ends, or what to hold
    double _refC = 0, _refH = 0;         // start of the move, or the moving reference
    double _nowC = 0, _nowH = 0;
    float _kc = 0, _kh = 0, _norm = 1, _edge = 0, _startTime = 0, _offset = 0, _sideC = 0, _sideH = 0;
    float _sideLast = 0, _sideRate = 0, _sideSum = 0;
    float _goalC = 0, _goalH = 0, _speedC = 0, _speedH = 0, _smoothC = 0, _smoothH = 0;
    Limits _slewC{}, _slewH{};
    EvoSCurve _curve;
    float _sideMax = 1; // mm*s, one degree of heading for a second
    uint32_t _launchCount[2] = {0, 0};
    bool _moved[2] = {false, false}, _correcting[2] = {false, false};
    float _trackSpeed = 0;
    bool _landing = false; // the move is still closing its last mm
    uint32_t _landUs = 0;

    // h is the lead measured by the encoders plus _shift. The gyro corrects
    // _shift slowly, so its delay does not matter to the fast wheel control.
    EvoHeading *volatile _gyro = nullptr;
    double _gyroZero = 0, _shift = 0;  // mm
    double _slowShift = 0, _slowH = 0; // about 2 s behind, to notice a gyro that cannot be right
    uint32_t _gyroUs = 0;
    // With a gyro, the moves aim at one heading that carries over from move to
    // move, so that their errors do not add up. Nothing to aim at: start from
    // the measured heading.
    EvoHeading *_linedUp = nullptr; // _gyroZero belongs to this gyro
    double _aimH = 0;
    volatile bool _aimed = false;
    bool _turning = false; // the running move changes the heading
    void interrupted();
    void movedByOthers();
    const char *mergeGyro(double encoderH, uint32_t us, float dt);

    uint8_t mask() const;
    bool submit(State state, bool pending, bool wait);
    bool accept(const Request &request, bool wait);
    float fastest() const;

    uint32_t period() const;
    void tick(const int32_t (&counts)[6], int32_t (&duties)[6]);
    void beginMove();
    void startRun(uint32_t us);
    void run(uint32_t us, float dt, int32_t (&out)[2]);
    void velocityStep(float dt, int32_t (&out)[2]);
    void holdStep(float dt, int32_t (&out)[2]);
    float side(float error, float dt);
    void resetSide() { _sideLast = _sideRate = _sideSum = 0; }
    void finish(bool ok, const char *reason, MotorStop then);
    void cancel(const char *reason);
};

/** One task serves every group: one encoder read and one power write per cycle, for up to six motors. */
class EvoMotionEngine
{
public:
    static bool start(EvoX1EV2 *board, const char *&error);
    static bool lock();
    static void unlock();
    /** Takes the motors from any other group. Call with the lock held. */
    static void claim(EvoMotionGroup *group, uint8_t mask);
    /** Lets plain EvoMotor commands take a motor back. */
    static void release(EvoX1EV2 *board, uint8_t port);
    static void drop(EvoMotionGroup *group);
    static void wake();
    static bool counts(int32_t (&counts)[6]);
    /** One control cycle. Returns the time to the next one in microseconds, or 0 when idle. */
    static uint32_t step();

private:
    static void task(void *parameter);
    static void cancelAll(const char *reason);
};

/// @endcond

#endif
