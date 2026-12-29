#ifndef EVO_MOTORPAIR_H
#define EVO_MOTORPAIR_H

#include "../motors/EvoMotor.h"
#include "../sensors/EvoIMU.h"
#include "EvoMotion.h"

/**
 * @class EvoMotorPair
 * @brief Two motors that drive a robot.
 *
 * There are two sets of functions, which can be mixed:
 * - move(), moveDegrees(), moveTime(), StraightDegreesIMU() and spotTurnGyro() take motor power.
 * - straight(), turn(), arc() and drive() take mm, mm/s and degrees, like a Pybricks DriveBase.
 *   Positive is forward and to the right. They follow an S-curve and take the heading from the
 *   wheel encoders, or from a gyro after use_gyro(). They need an EvoX1EV2 with RP2354B firmware
 *   1.3 and two motors of a type with a profile. Otherwise they return false, and last_error()
 *   says why.
 *
 * @code
 * EvoX1EV2 evo;
 * EvoMotor left(M2, EVOMotor200, true), right(M1, EVOMotor200);
 * EvoMotorPair robot(left, right, 64, 124); // wheel diameter, wheel spacing in mm
 *
 * void setup() {
 *     evo.begin();
 *     robot.settings(330, {400, 300}); // top speed, {acceleration, deceleration}
 *     robot.straight(500);
 *     robot.turn(90);
 * }
 * @endcode
 */
class EvoMotorPair
{
private:
    EvoMotor *_m1;
    EvoMotor *_m2;
    EvoIMU *_imu;
    bool _imuAvailable = false, _useImu = false;
    int _startSpeed = 800, _endSpeed = 800, _accel = 10000, _decel = 10000;
    int _kpSync = 70, _kiSync = 5, _kdSync = 800;
    float _kpGyro = 70, _kiGyro = 10, _kdGyro = 1200;
    int _kpIMU = 10, _kdIMU = 50;
    MotorStop _stopBehavior = MotorStop::BRAKE;

public:
    /** Speeds of straight() and turn(). */
    struct Settings
    {
        float straight_speed;
        evolib::Acceleration straight_acceleration;
        float turn_rate;
        evolib::Acceleration turn_acceleration;
    };
    /** What the robot has driven: mm, mm/s, degrees and degrees per second. */
    struct State
    {
        float distance, speed, angle, turn_rate;
    };

private:
    EvoMotionGroup _group;
    EvoHeading *_gyro = nullptr;
    float _wheel = 0, _track = 0, _trim = 0, _mmPerDegree = 1;
    double _distance = 0, _angle = 0; // offsets
    Settings _settings{330, {400, 300}, 0, 0};
    bool ready() { return _group.ready() || begin(); }
    bool haltControlled(MotorStop how) { return _group.ready() && _group.halt(how); }
    bool resetGyro();
    bool path(float c, float h, MotorStop then, bool wait);
    EvoMotionGroup::Limits straightLimits() const;
    EvoMotionGroup::Limits turnLimits() const;

public:
    /**
     * @brief Constructor to initialize a motor pair.
     * @param m1 Pointer to the first EvoMotor.
     * @param m2 Pointer to the second EvoMotor.
     * @param imu Pointer to the EvoIMU sensor.
     */
    EvoMotorPair(EvoMotor *m1, EvoMotor *m2, EvoIMU *imu = nullptr);

    /**
     * @brief Constructor for a robot that drives in mm and degrees.
     * @param left Left motor. Flip the motors so that both drive forward.
     * @param right Right motor, of the same type.
     * @param wheel_diameter In mm. Decrease it if the robot drives too short.
     * @param axle_track Distance between the wheels in mm. Increase it if the robot turns too little.
     * @param trim Left wheel travel per turn over the right, minus 1. Raise it if the robot drifts right going forward.
     */
    EvoMotorPair(EvoMotor &left, EvoMotor &right, float wheel_diameter, float axle_track, float trim = 0);

    /** @brief Describes the robot, if the constructor did not. See there for the values. Call it before the first move. */
    void set_robot(float wheel_diameter, float axle_track, float trim = 0);

    /** @brief Optional: checks the board, motors and robot values now instead of at the first move. */
    bool begin();

    // With a gyro, these moves follow one absolute heading: each starts from the heading where the last one
    // should have ended, and corrects what is left. It starts again from the measured heading after reset(), after
    // a turn that did not finish, after drive() with a turn rate, and after any move without the gyro.
    // reset_gyro makes the present heading 0 before the move. It does nothing without a gyro.

    /** @brief Drives straight for a distance in mm. */
    bool straight(float distance, MotorStop then = HOLD, bool wait = true, bool reset_gyro = false);
    /** @brief Turns in place by an angle, or to a heading if absolute. */
    bool turn(float angle, MotorStop then = HOLD, bool wait = true, bool absolute = false, bool reset_gyro = false);
    /** @brief Drives along a circle, to the right for a positive radius. A negative angle drives it in reverse. */
    bool arc(float radius, float angle, MotorStop then = HOLD, bool wait = true, bool reset_gyro = false);
    /** @brief The same, for a distance in mm along the circle. */
    bool arc_distance(float radius, float distance, MotorStop then = HOLD, bool wait = true, bool reset_gyro = false);
    /** @brief Keeps driving until the next command. Speed in mm/s, turn rate in deg/s. */
    bool drive(float speed, float turn_rate, bool reset_gyro = false);

    /**
     * @brief Sets the gyro, for example an IMU, and uses it for the heading of the moves above from now on.
     * Stops the robot. Keep it still. The gyro must lie flat with its top up.
     * A move ends with an error if the gyro stops answering.
     */
    bool use_gyro(EvoHeading &gyro);
    /**
     * @brief Turns the gyro off, or on again after it was set. Stops the robot.
     * The heading is kept if the robot did not move in between. Otherwise the gyro continues from the present angle().
     */
    bool use_gyro(bool on);

    /** @brief True when no straight(), turn() or arc() is running. */
    bool done() const { return _group.done(); }
    /** @brief True while a wheel cannot turn with all the power it may use. */
    bool stalled() const { return _group.stalled(); }
    /** @brief Distance driven in mm, from the encoders. */
    float distance() { return state().distance; }
    /** @brief Heading in degrees, clockwise positive, without wrapping at 360. */
    float angle() { return state().angle; }
    State state();
    /** @brief Stops, then sets the distance and angle. The next move starts from the heading the robot then has. */
    bool reset(float distance = 0, float angle = 0);

    /** @brief Speeds for straight() and turns, in mm and degrees. Accelerations take one value, or {acceleration, deceleration}. */
    void settings(float straight_speed, evolib::Acceleration straight_acceleration, float turn_rate, evolib::Acceleration turn_acceleration);
    /** @brief The same. Turns follow at 60 % of the wheel speed. */
    void settings(float straight_speed, evolib::Acceleration straight_acceleration);
    Settings settings() const { return _settings; }

    /** @brief Why the last of these moves failed, or an empty string. */
    const char *last_error() const { return _group.error(); }

    /**
     * @brief Sets the start speed for the motors.
     * @param startSpeed The minimum speed value.
     */
    void setStartSpeed(int startSpeed);

    /**
     * @brief Sets the end speed for the motors.
     * @param endSpeed The minimum speed value.
     */
    void setEndSpeed(int endSpeed);

    /**
     * @brief Sets the acceleration parameters.
     * @param accel The acceleration factor.
     */
    void setAcceleration(int accel);

    /**
     * @brief Gets the current acceleration parameters.
     * @return The acceleration factor.
     */
    int getAcceleration();

    /**
     * @brief Sets the deceleration parameters.
     * @param decel The deceleration factor.
     */
    void setDeceleration(int decel);

    /**
     * @brief Gets the current deceleration parameters.
     * @return The deceleration factor.
     */
    int getDeceleration();

    /**
     * @brief Sets the proportional-integral-derivative (PID) control parameters for the motor pairing.
     * @param kp The proportional gain.
     * @param ki The integral gain.
     * @param kd The derivative gain.
     */
    void setSyncPID(int kp, int ki, int kd);

    /**
     * @brief Sets the proportional-integral-derivative (PID) control parameters for the gyro.
     * @param kp The proportional gain.
     * @param ki The integral gain.
     * @param kd The derivative gain.
     */
    void setGyroPID(float kp, float ki, float kd);

    /**
     * @brief Sets the stopping behavior for the motors.
     * @param stopBehavior The stopping behavior (HOLD, BRAKE, or COAST).
     */
    void setStopBehavior(MotorStop stopBehavior);

    /**
     * @brief Moves the motors at the specified speeds.
     * @param leftSpeed Speed for the left motor.
     * @param rightSpeed Speed for the right motor.
     */
    void move(int leftSpeed, int rightSpeed);

    /**
     * @brief Moves the motors a specified number of degrees.
     * @param leftSpeed Speed for the left motor.
     * @param rightSpeed Speed for the right motor.
     * @param degrees The number of degrees to move.
     * @param stopBehaviour The stopping behavior after movement (HOLD, BRAKE, or COAST) Default is hold.
     */
    void moveDegrees(int leftSpeed, int rightSpeed, int degrees, MotorStop stopBehaviour = MotorStop::BRAKE);

    /**
     * @brief Moves the motors for a specified duration.
     * @param leftSpeed Speed for the left motor.
     * @param rightSpeed Speed for the right motor.
     * @param timems Duration in milliseconds.
     * @param slowdowntime Duration where the motors start to slow down.
     * @param stopBehaviour The stopping behavior after movement (HOLD, BRAKE, or COAST) Default is hold.
     */
    void moveTime(int leftSpeed, int rightSpeed, int timems, int slowdowntime = 200, MotorStop stopBehaviour = MotorStop::BRAKE);

    /**
     * @brief Moves the motors following a Condition with the IMU.
     * @param motorSpeed Speed for the motors.
     * @param degrees The number of degrees to move.
     * @param heading The target heading angle. If -1, the current heading is maintained.
     * @param stopBehaviour The stopping behavior after movement (HOLD, BRAKE, or COAST) Default is hold.
     */
    void StraightDegreesIMU(int motorSpeed, int degrees, int heading = -1, MotorStop stopBehaviour = MotorStop::BRAKE);

    /**
     * @brief Performs a spot turn to a specific heading using the IMU.
     * @param motorSpeed The speed of the turn.
     * @param heading The target heading angle.
     * @param reset Settign true will reset the IMU heading.
     * @param stopBehaviour The stopping behavior after movement (HOLD, BRAKE, or COAST).
     */
    void spotTurnGyro(int motorSpeed, float heading, bool reset = true, MotorStop stopBehaviour = MotorStop::BRAKE);

    /**
     * @brief Stops both motors based on the stop behavior.
     */
    void stop();

    /**
     * @brief Applies braking to both motors.
     */
    void brake();

    /**
     * @brief Coasts both motors to a stop.
     */
    void coast();

    /**
     * @brief Holds the current position of both motors.
     */
    void hold();

    /**
     * @brief Resets both motor angles to zero.
     */
    void resetAngle();
};
#endif