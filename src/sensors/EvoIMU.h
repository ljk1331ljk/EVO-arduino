/**
 * @file EvoIMU.h
 * @brief BNO055 orientation sensor.
 */
#ifndef EVO_IMU_H
#define EVO_IMU_H

#include "../helper/EvoI2CDevice.h"
#include "../helper/AdafruitSensors/Adafruit_BNO055.h"
#include "../pybricks/EvoParameters.h"
#include "../robotics/EvoMotion.h"

/**
 * @class EvoIMU
 * @brief BNO055 orientation sensor on an I2C port. robot.use_gyro(imu) makes an EvoMotorPair steer by it.
 *
 * Has two sets of functions. ready() to acceleration() are used like Pybricks hub.imu and leave out the
 * compass, which motors disturb. resetHeading() to getEulerZ() are the older ones and use the compass,
 * unless the program also uses one of the others or use_gyro(). Axes are those printed on the sensor.
 */
class EvoIMU : public EvoHeading
{
public:
    /** @brief Rotation around the two level axes in degrees. */
    struct Tilt
    {
        float pitch, roll;
    };

    /**
     * @brief Constructs an EvoIMU object.
     * @param channel The I2C channel to use.
     */
    EvoIMU(I2CChannel channel) : _channel(channel) {}
    ~EvoIMU();
    EvoIMU(const EvoIMU &) = delete;
    EvoIMU &operator=(const EvoIMU &) = delete;

    /**
     * @brief Starts the sensor. Optional: the first reading does it too.
     * @return True if the sensor answers.
     */
    bool begin();

    /** @brief True once the gyro is calibrated. Keep the robot still for a few seconds. */
    bool ready();
    /** @brief True while the sensor does not rotate. */
    bool stationary();
    /** @brief Degrees, clockwise positive, without wrapping at 360. Read it at least once per half turn. */
    float heading();
    /** @brief Makes heading() start from this angle. */
    void reset_heading(float angle = 0);
    /** @brief Pitch and roll in degrees. */
    Tilt tilt();
    /** @brief deg/s around an axis. */
    float angular_velocity(evolib::Axis axis);
    /** @brief mm/s² along an axis, including gravity. */
    float acceleration(evolib::Axis axis);

    /**
     * @brief Sets the reference heading for getRelativeHeading().
     */
    void resetHeading();

    /**
     * @brief Difference between the current heading and the reference heading.
     * @return Relative heading in degrees, without wrapping at 360.
     */
    float getRelativeHeading();

    /**
     * @brief Gets the Euler angles of the sensor.
     * @param x Pointer to store the X angle.
     * @param y Pointer to store the Y angle.
     * @param z Pointer to store the Z angle.
     */
    void getEuler(float *x, float *y, float *z);

    /**
     * @brief Gets the euler angle in the x direction of the sensor.
     * @return Angle in degrees.
     */
    float getEulerX();

    /**
     * @brief Gets the euler angle in the y direction of the sensor.
     * @return Angle in degrees.
     */
    float getEulerY();

    /**
     * @brief Gets the euler angle in the z direction of the sensor.
     * @return Angle in degrees.
     */
    float getEulerZ();

    /** @brief Used by EvoMotorPair: measures in the background from now on. */
    bool startHeading() override;
    bool latestHeading(double &degrees, uint32_t &us) override;

private:
    I2CChannel _channel;
    uint8_t _address = 0;
    Adafruit_BNO055 *_sensor = nullptr;
    bool _gyroOnly = false; // without the compass
    float _last = 0;
    double _turned = 0, _offset = 0;
    uint32_t _measuredUs = 0;
    volatile bool _restarted = false;
    TaskHandle_t _task = nullptr;
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;

    float _referenceHeading = 0;
    float _lastRelativeHeading = 0;
    int _rotationCount = 0;

    bool start(bool gyroOnly, uint32_t waitMs = 0);
    bool read(uint8_t reg, uint8_t *data, int size);
    bool vector(uint8_t reg, float scale, float (&v)[3]);
    bool measure();
    static void run(void *imu);
};
#endif
