/**
 * @file EvoMotor.h
 * @brief Class for controlling various types of motors with encoders using the EvoPWMDriver.
 */

#ifndef EVOMOTOR_H
#define EVOMOTOR_H
#include "../helper/EvoPWMDriver.h"
#include "../controllers/SelectedController.h"
#include "../helper/ESP32Encoder/ESP32Encoder.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "../EvoX1EV2.h"
#include "../pybricks/EvoParameters.h"
#include "EvoMotorProfile.h"

class EvoMotionGroup;

/**
 * @struct MotorPins
 * @brief Structure to store motor pin configurations.
 */
struct MotorPins
{
    uint8_t power1; /**< PWM power pin 1 */
    uint8_t power2; /**< PWM power pin 2 */
    uint8_t tach1;  /**< Encoder signal pin 1 */
    uint8_t tach2;  /**< Encoder signal pin 2 */
};

/**
 * @enum MotorType
 * @brief Enumeration of different motor types supported.
 */
enum MotorType
{
    GENERICWITHENCODER,    /**< Generic motor with encoder */
    GENERICWITHOUTENCODER, /**< Generic motor without encoder */
    EV3LargeMotor,         /**< EV3 Large Motor */
    EV3MediumMotor,        /**< EV3 Medium Motor */
    GeekServoDCMotor,      /**< GeekServo DC Motor */
    ITERMK495,             /**< ITERMotor 495rpm */
    ITERMK330,             /**< ITERMotor 330rpm */
    ITERMK195,             /**< ITERMotor 195rpm */
    EVOMotor300,           /**< EVO Motor 300 */
    EVOMotor100,           /**< EVO Motor 100 */
    EVOMotor200            /**< EVO Motor 200 */
};

/**
 * @enum MotorPort
 * @brief Enumeration of available motor ports.
 */
enum MotorPort
{
    M1 = 8,
    M2 = 10,
    M3 = 12,
    M4 = 14,
    M5 = 16, // EvoX1EV2 only
    M6 = 18  // EvoX1EV2 only
};

/**
 * @enum MotorStop
 * @brief Enumeration of motor states.
 */
enum MotorStop
{
    BRAKE, /**< Motor is braking */
    COAST, /**< Motor is coasting */
    HOLD   /**< Motor is holding position */
};

/** The same values with their Pybricks spelling, such as Stop::HOLD. */
struct Stop
{
    static constexpr MotorStop COAST = MotorStop::COAST, BRAKE = MotorStop::BRAKE, HOLD = MotorStop::HOLD;
};

/**
 * @class EvoMotor
 * @brief Class to control a motor with or without an encoder.
 *
 * There are two sets of functions, which can be mixed:
 * - run(), runAngle(), runTime() and the other camelCase functions take a power from -4095 to 4095.
 * - run_speed(), run_angle(), run_time() and the other functions with an underscore take
 *   degrees and degrees per second, like Pybricks. They control the speed and accelerate
 *   smoothly. They need an EvoX1EV2 with RP2354B firmware 1.3 and a motor type with a
 *   profile. On other boards they return false, and last_error() says why.
 */
class EvoMotor
{
    friend class EvoMotionGroup;
    friend class EvoMotorPair;

private:
    enum runMode
    {
        NONE,
        TIME,
        COUNT,
        ANGLE,
        TARGET,
        STALLED,
        HOLDPOS,
    } _runMode = runMode::NONE;

    MotorType _motorType;
    MotorPort _motorPort;
    MotorPins _motorPins{};
    EvoX1EV2 *_board = nullptr;
    uint8_t _remotePort = 0;
    bool _remoteEncoderFlip = false;
    int32_t _remoteOffset = 0, _remoteLastCount = 0;

    int _maxSpd, _minSpd;
    bool _motorFlip, _encoderAvailable;
    int _countPerRevolution;

    // Motor runtime parameters
    MotorStop _motorState = COAST, _motorStopBehaviour = BRAKE;
    uint16_t _holdPower = 2000;
    int _stallThreshold = 360;
    int _targetValue, _targetSpeed, _targetThen, _targetEncoder = 0;
    int _measuredSpeed = 0;
    float _kp = 2000, _kd = 5000;

    ESP32Encoder encoder;
    EvoPWMDriver &driver = EvoPWMDriver::getInstance();
    TaskHandle_t motorTaskHandle = nullptr;
    bool motorTaskSuspended = false;
    void pauseMotorTask();
    void resumeMotorTask();
    static void motorControlTask(void *parameter);
    static void motorSpeedTask(void *parameter);
    void move(int speed);

    // Speed-controlled moves, see EvoMotorMoves.cpp.
    EvoMotionGroup *_group = nullptr;
    float _gear = 1, _maxSpeed = 5000;
    evolib::Acceleration _acceleration = 2000;
    EvoMotionGroup &group();
    bool controlled();
    bool haltControlled(MotorStop how);
    float mmPerDegree() const;
    double groupOffset() const;
    void setParameters(MotorPort motorPort, bool motorFlip, int maxSpd, int minSpd, float kp, float kd, bool encoderAvailable, int countPerRevolution = 0);

public:
    /**
     * @brief Constructor for EvoMotor.
     * @param motorPort The motor port.
     * @param motorType The type of motor.
     * @param motorFlip Whether the motor direction should be flipped.
     * @param gearRatio Motor turns per turn of the output, for example 3 for a 12-tooth gear driving
     * 36 teeth. Only used by the functions that take degrees per second, and by angle() and speed().
     */
    EvoMotor(MotorPort motorPort, MotorType motorType = GENERICWITHENCODER, bool motorFlip = false, float gearRatio = 1);
    /** Use the SPI motor backend. Call board.begin() before motor.begin(). */
    EvoMotor(EvoX1EV2 &board, MotorPort motorPort, MotorType motorType = GENERICWITHENCODER, bool motorFlip = false);

    /**
     * @brief Initializes the motor. Call begin() of the board first.
     * @return false if the board is not ready or does not have this motor port.
     */
    bool begin();

    /**
     * @brief Flips the direction of the encoder.
     * @param flip Whether the encoder direction should be flipped.
     */
    void flipEncoderDirection(bool flip);

    /**
     * @brief Sets the minimum and maximum speed of the motor.
     * @param maxSpd Maximum speed.
     * @param minSpd Minimum speed.
     */
    void setSpeedLimit(int maxSpd, int minSpd);

    /**
     * @brief Gets the speed limits.
     * @param maxSpd Pointer to store the maximum speed.
     * @param minSpd Pointer to store the minimum speed
     */
    void getSpeedLimit(int *maxSpd, int *minSpd);

    /**
     * @brief Sets encoder availability.
     */
    void setEncoderAvailable(bool avail);

    /**
     * @brief Checks if encoder is available.
     * @return True if encoder is available, false otherwise.
     */
    bool isEncoderAvailable();

    /**
     * @brief Sets encoder count per revolution.
     */
    void setCountPerRevolution(int countPerRevolution);

    /**
     * @brief Gets encoder count per revolution.
     * @return The count per revolution.
     */
    int getCountPerRevolution();

    /**
     * @brief Sets the encoder count.
     */
    void setCount(int count);

    /**
     * @brief Gets the encoder count.
     * @return The encoder count.
     */
    int getCount();

    /**
     * @brief Resets the encoder count.
     */
    void resetCount();

    /**
     * @brief Sets the current motor angle.
     */
    void setAngle(int degrees);

    /**
     * @brief Gets the current motor angle.
     * @return The angle in degrees.
     */
    int getAngle();

    /**
     * @brief Resets the motor angle.
     */
    void resetAngle();

    /**
     * @brief Checks if the motor is stalled.
     * @return True if stalled, false otherwise.
     */
    bool isStalled();

    /**
     * @brief Sets motor stall thresholds.
     */
    void setStallThreshold(int threshold);

    /**
     * @brief Sets motor stop behavior.
     */
    void setStopBehaviour(MotorStop motorStopState);

    /**
     * @brief Stops the motor based on the stop behaviour set using setStopBehaviour(MotorState motorStopState).
     */
    void stop();

    /**
     * @brief Holds the motor in its current position.
     */
    void hold();

    /**
     * @brief Set power used when holding
     * @param power power to hold (0-4096)
     */
    void setHoldPower(uint16_t power);

    /**
     * @brief Removes power from the motors.
     */
    void coast();

    /**
     * @brief Applys braking force on the motor to stop the motor.
     */
    void brake();

    /**
     * @brief Runs the motor at a specified speed.
     * @param speed Motor speed.
     */
    void run(int speed);

    /**
     * @brief Runs the motor for a specified encoder count.
     * @param speed Motor speed.
     * @param count Encoder count.
     * @param blocking Wait for action to be completed.
     */
    void runCount(int speed, int count, bool blocking = true);

    /**
     * @brief Runs the motor for a specified motor degree.
     * @param speed Motor speed.
     * @param degrees Motor degrees.
     * @param blocking Wait for action to be completed.
     */
    void runAngle(int speed, int degrees, bool blocking = true);

    /**
     * @brief Runs the motor for a specified time.
     * @param speed Motor speed.
     * @param timeMS Time in miliseconds.
     * @param blocking Wait for action to be completed.
     */
    void runTime(int speed, int timeMS, bool blocking = true);

    /**
     * @brief Runs the motor to a specified absolute position.
     * @param speed Motor speed.
     * @param angle Motor absolute degree.
     * @param then Motor stop action after moving to target.
     * @param blocking Wait for action to be completed.
     */
    void runTarget(int speed, int angle, MotorStop then = MotorStop::HOLD, bool blocking = true);

    /**
     * @brief Sets PD control values for runTarget()
     * @param kp Proportional gain.
     * @param kd Derivative gain.
     */
    void setTargetPD(float kp, float kd);

    /**
     * @brief Gets the PD control values for runTarget()
     * @param kp Pointer to store proportional gain.
     * @param kd Pointer to store derivative gain.
     */
    void getTargetPD(float *kp, float *kd);

    /**
     * @brief Runs the motor until it is stalled.
     * @param speed Motor speed.
     * @param blocking Wait for action to be completed.
     */
    void runUntilStalled(int speed, bool blocking = true);

    /**
     * @brief Gets the motor speed
     * @return speed in deg/s
     */
    int getSpeed();

    // ---- Functions in degrees and degrees per second, like Pybricks ----

    /** @brief Angle in degrees, at the output of the gears. Shares its zero with getAngle(). */
    float angle();
    /** @brief Sets the angle. Does not affect an EvoMotorPair that uses this motor. */
    void reset_angle(float angle = 0);
    /** @brief Speed in degrees per second over about the last 100 ms. */
    float speed();
    /** @brief True while a speed-controlled motor cannot turn with all the power it may use. */
    bool stalled() const;
    /** @brief True when no speed-controlled move is running. */
    bool done() const;

    /** @brief Keeps running at this speed until the next command. For a power, use run(). */
    bool run_speed(float speed);
    /** @brief Runs at a power from -100 to 100 %, without speed control. */
    bool dc(float duty);
    /** @brief Runs for a time in milliseconds. Keeps pushing if the motor is blocked. */
    bool run_time(float speed, uint32_t time, MotorStop then = HOLD, bool wait = true);
    /** @brief Turns by an angle. A negative speed or angle turns backwards. */
    bool run_angle(float speed, float rotation_angle, MotorStop then = HOLD, bool wait = true);
    /** @brief Turns to an angle. The sign of the speed does not matter. */
    bool run_target(float speed, float target_angle, MotorStop then = HOLD, bool wait = true);
    /** @brief Runs until the motor is blocked and returns the angle there. duty_limit is the most power it may use, in %. */
    float run_until_stalled(float speed, MotorStop then = COAST, float duty_limit = 100);
    /** @brief Follows an angle that you keep changing, without smooth acceleration. */
    bool track_target(float target_angle);

    /** @brief Top speed in deg/s, and acceleration in deg/s², or {acceleration, deceleration}. Used from the next command on. */
    void limits(float speed, evolib::Acceleration acceleration);
    /** @brief Uses a measured profile instead of the built-in one of the motor type. */
    void set_profile(const EvoMotorProfile &profile);
    /** @brief Why the last speed-controlled command failed, or an empty string. */
    const char *last_error() const;
};

#endif
