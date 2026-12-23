/**
 * @file EvoDriveBase.h
 * @brief Straight S-curve moves for two-wheel robots on the EvoX1EV2.
 */

#ifndef EVO_DRIVEBASE_H
#define EVO_DRIVEBASE_H

#include "../motors/EvoMotor.h"
#include "../motors/EvoMotorProfile.h"

/**
 * @class EvoDriveBase
 * @brief Drives two profiled motors a set distance in a straight line.
 *
 * Needs an EvoX1EV2 with RP2354B firmware 1.3 or newer. Steering uses the wheel
 * encoders only, so wheel slip is not corrected. Distances are in mm, speeds in
 * mm/s, accelerations in mm/s².
 *
 * @code
 * EvoX1EV2 board;
 * EvoMotor left(M1, EVOMotor300, true);
 * EvoMotor right(M2, EVOMotor300);
 * EvoDriveBase robot(left, right);
 *
 * void setup() {
 *     board.begin();
 *     left.begin();
 *     right.begin();
 *     robot.setRobot(64, 124);        // wheel diameter, wheel spacing
 *     robot.setMotion(330, 400, 300); // top speed, acceleration, deceleration
 *     robot.begin();
 *     robot.straight(250);
 *     robot.straight(-250);
 * }
 * @endcode
 *
 * While a move runs, the board brakes between PWM pulses on every port that
 * receives a new power. Other motors therefore run faster at the same power
 * if they are commanded during a move.
 */
class EvoDriveBase
{
public:
    /**
     * @brief Constructor. Flip the motors so that positive power drives both forward.
     * @param left Left motor.
     * @param right Right motor, of the same type.
     */
    EvoDriveBase(EvoMotor &left, EvoMotor &right);

    /**
     * @brief Describes the robot. Set once per robot.
     * @param wheelDiameter Wheel diameter in mm.
     * @param wheelSpacing Distance between the wheel centres in mm.
     * @param trim Left wheel travel per turn over the right, minus 1. For example
     * 0.02 if the left wheel travels 2 % further. Raise it if the robot drifts
     * right going forward, lower it if it drifts left.
     */
    void setRobot(float wheelDiameter, float wheelSpacing, float trim = 0);

    /**
     * @brief Sets the motion used by straight(distance).
     * @param topSpeed Top speed in mm/s. Lowered when the distance is too short or the motors too slow.
     * @param acceleration Peak acceleration in mm/s².
     * @param deceleration Peak deceleration in mm/s².
     */
    void setMotion(float topSpeed, float acceleration, float deceleration);

    /** @brief Sets only the top speed in mm/s. */
    void setTopSpeed(float topSpeed);
    /** @brief Sets only the peak acceleration in mm/s². */
    void setAcceleration(float acceleration);
    /** @brief Sets only the peak deceleration in mm/s². */
    void setDeceleration(float deceleration);

    /**
     * @brief Uses a measured profile instead of the built-in one for the motor type.
     */
    void setMotorProfile(const EvoMotorProfile &profile);

    /**
     * @brief Checks the board, firmware, motors and settings. Call after begin() of the board and both motors.
     * @return true if ready to move, otherwise see lastError().
     */
    bool begin();

    /**
     * @brief Drives straight and brakes, using the motion from setMotion().
     * @param distance Distance in mm, at least 20. Negative drives backwards.
     * @param blocking Wait for the move to finish.
     * @return true if the move finished, or started when not blocking. Otherwise see lastError().
     */
    bool straight(float distance, bool blocking = true);

    /**
     * @brief Drives straight with a motion for this move only.
     * @param distance Distance in mm, at least 20. Negative drives backwards.
     * @param topSpeed Top speed in mm/s.
     * @param acceleration Peak acceleration in mm/s².
     * @param deceleration Peak deceleration in mm/s².
     * @param blocking Wait for the move to finish.
     */
    bool straight(float distance, float topSpeed, float acceleration, float deceleration, bool blocking = true);

    /** @brief Checks whether a move is still running. */
    bool isMoving() const { return _moving; }

    /** @brief Brakes and ends the current move. */
    void stop();

    /** @brief Distance covered by the last finished move in mm, from the encoders. */
    float lastDistance() const { return _distance; }

    /** @brief Top speed planned for the last move in mm/s, after any lowering. */
    float lastTopSpeed() const { return _plannedSpeed; }

    /** @brief Why the last call failed, or an empty string. */
    const char *lastError() const { return _error; }

private:
    struct Motion
    {
        float topSpeed, acceleration, deceleration;
    };

    EvoMotor &_left, &_right;
    EvoX1EV2 *_board = nullptr;
    EvoMotorProfile _profile{};
    bool _customProfile = false, _ready = false;
    float _wheel = 0, _track = 0, _trim = 0;
    Motion _motion{330, 400, 300}, _active{};
    float _target = 0, _distance = 0, _plannedSpeed = 0;
    volatile bool _moving = false, _abort = false, _ok = false;
    const char *_error = "";

    static void moveTask(void *parameter);
    bool runMove();
    bool fail(const char *reason);
    bool start(float distance, const Motion &motion, bool blocking);
    bool power(int left, int right);
    bool brakeWheels();
    bool readWheels(int32_t (&counts)[2]);
    bool waitStill();
};

#endif
