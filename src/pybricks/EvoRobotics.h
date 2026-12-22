/**
 * @file EvoRobotics.h
 * @brief Pybricks-style Motor and DriveBase for the EvoX1EV2 (EvolutionX1E V4.0).
 *
 * Both need RP2354B firmware 1.3 and a motor type with a profile. Functions
 * return false when something is wrong; last_error() says what.
 */

#ifndef EVO_ROBOTICS_H
#define EVO_ROBOTICS_H

#include "EvoParameters.h"
#include "../robotics/EvoMotion.h"

namespace evo
{
    /** A motor with a rotation sensor. Angles in degrees, speeds in deg/s. */
    class Motor
    {
    public:
        /**
         * @param port M1 to M6.
         * @param positive_direction Direction for positive speeds.
         * @param gear_ratio Motor turns per turn of the output, for example 3 for a 12-tooth gear driving 36 teeth.
         * @param type Motor type, which selects its measured profile.
         */
        Motor(MotorPort port, Direction positive_direction = Direction::CLOCKWISE, float gear_ratio = 1, MotorType type = EVOMotor300);

        /** Optional: connects now instead of at the first command. */
        bool begin();

        float angle();
        /** Sets the angle. Does not affect a DriveBase that uses this motor. */
        void reset_angle(float angle = 0);
        /** Speed over about the last 100 ms. */
        float speed();
        /** True while the motor cannot turn with all the power it may use. */
        bool stalled() const { return _group.stalled(); }
        /** True when no move is running. */
        bool done() const { return _group.done(); }

        bool stop() { return halt(Stop::COAST); }
        bool brake() { return halt(Stop::BRAKE); }
        bool hold() { return halt(Stop::HOLD); }

        /** Keeps running at this speed until the next command. */
        bool run(float speed);
        /** Runs at a power from -100 to 100 % without speed control. */
        bool dc(float duty);
        /** Runs for a time in milliseconds. Keeps pushing if the motor is blocked. */
        bool run_time(float speed, uint32_t time, Stop then = Stop::HOLD, bool wait = true);
        /** Turns by an angle. A negative speed or angle turns backwards. */
        bool run_angle(float speed, float rotation_angle, Stop then = Stop::HOLD, bool wait = true);
        /** Turns to an angle. The sign of the speed does not matter. */
        bool run_target(float speed, float target_angle, Stop then = Stop::HOLD, bool wait = true);
        /** Runs until the motor is blocked and returns the angle there. duty_limit is the most power it may use, in %. */
        float run_until_stalled(float speed, Stop then = Stop::COAST, float duty_limit = 100);
        /** Follows an angle that you keep changing, without smooth acceleration. */
        bool track_target(float target_angle);

        /** Top speed in deg/s, and acceleration in deg/s², or {acceleration, deceleration}. Used from the next command on. */
        void limits(float speed, Acceleration acceleration);
        void set_profile(const EvoMotorProfile &profile);
        const char *last_error() const { return _group.error(); }

    private:
        friend class DriveBase;
        EvoMotor _motor;
        EvoMotionGroup _group;
        float _gear, _mmPerDegree;
        double _offset = 0; // degrees
        float _maxSpeed = 5000;
        Acceleration _acceleration = 2000;

        bool halt(Stop how);
        EvoMotionGroup::Limits limits(float speed) const;
    };

    /**
     * Two motors that drive a robot. Distances in mm, speeds in mm/s, angles in
     * degrees. Positive is forward and clockwise. The heading comes from the
     * wheel encoders, which do not see wheel slip, or from a gyro after
     * use_gyro(). All functions work the same way with both.
     */
    class DriveBase
    {
    public:
        struct Settings
        {
            float straight_speed;
            Acceleration straight_acceleration;
            float turn_rate;
            Acceleration turn_acceleration;
        };
        struct State
        {
            float distance, speed, angle, turn_rate;
        };

        /**
         * @param wheel_diameter In mm. Decrease it if the robot drives too short.
         * @param axle_track Distance between the wheels in mm. Increase it if the robot turns too little.
         * @param trim Left wheel travel per turn over the right, minus 1. Raise it if the robot drifts right going forward.
         */
        DriveBase(Motor &left_motor, Motor &right_motor, float wheel_diameter, float axle_track, float trim = 0);

        /** Optional: connects now instead of at the first command. */
        bool begin();

        bool straight(float distance, Stop then = Stop::HOLD, bool wait = true);
        /** Turns in place by an angle, or to a heading if absolute. */
        bool turn(float angle, Stop then = Stop::HOLD, bool wait = true, bool absolute = false);
        /** Drives along a circle, to the right for a positive radius. A negative angle drives it in reverse. */
        bool arc(float radius, float angle, Stop then = Stop::HOLD, bool wait = true);
        /** The same, for a distance in mm along the circle. */
        bool arc_distance(float radius, float distance, Stop then = Stop::HOLD, bool wait = true);
        /** Keeps driving until the next command. Turn rate in deg/s. */
        bool drive(float speed, float turn_rate);

        /**
         * Sets the gyro, for example an IMU, and uses it for the heading from now on.
         * Stops the robot. Keep it still. The gyro must lie flat with its top up.
         * A move ends with an error if the gyro stops answering.
         */
        bool use_gyro(EvoHeading &gyro);
        /** Turns the gyro off, or on again after it was set. Stops the robot. */
        bool use_gyro(bool on);

        bool stop() { return halt(Stop::COAST); }
        bool brake() { return halt(Stop::BRAKE); }
        bool hold() { return halt(Stop::HOLD); }
        bool done() const { return _group.done(); }
        bool stalled() const { return _group.stalled(); }

        float distance() { return state().distance; }
        float angle() { return state().angle; }
        State state();
        /** Stops, then sets the distance and angle. */
        bool reset(float distance = 0, float angle = 0);

        /** Speeds for straight() and turns. Accelerations take one value, or {acceleration, deceleration}. */
        void settings(float straight_speed, Acceleration straight_acceleration, float turn_rate, Acceleration turn_acceleration);
        /** Turns follow at 60 % of the wheel speed. */
        void settings(float straight_speed, Acceleration straight_acceleration);
        Settings settings() const { return _settings; }

        const char *last_error() const { return _group.error(); }

    private:
        Motor &_left, &_right;
        EvoMotionGroup _group;
        EvoHeading *_gyro = nullptr;
        float _wheel, _track, _trim, _mmPerDegree;
        double _distance = 0, _angle = 0; // offsets
        Settings _settings;

        bool ready() { return _group.ready() || begin(); }
        bool halt(Stop how);
        bool path(float c, float h, Stop then, bool wait);
        EvoMotionGroup::Limits straightLimits() const;
        EvoMotionGroup::Limits turnLimits() const;
    };
}

#endif
