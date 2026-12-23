/**
 * @file EvoSensors.h
 * @brief Pybricks-style sensors: ColorSensor, DistanceSensor, IMU, TouchSensor, EV3ColorSensor and Buttons.
 *
 * Sensors connect at the first reading. begin() is optional and tells whether
 * the sensor answers. I2C sensors and the screen may be used from several tasks.
 */

#ifndef EVO_SENSORS_H
#define EVO_SENSORS_H

#include "EvoParameters.h"
#include "../robotics/EvoMotion.h"
#include "../sensors/EV3ColorSensor.h"
#include "../sensors/EV3TouchSensor.h"
#include "../sensors/EvoRGBColorSensor.h"
#include "../sensors/EvoTOF.h"
#include "../sensors/EvoTriButton.h"

// Not included here: its headers define a namespace called imu, a likely variable name.
class Adafruit_BNO055;

namespace evolib
{
    /** Evo RGB color sensor on an I2C port. Its light is always on, so it cannot measure ambient light. */
    class ColorSensor
    {
    public:
        static constexpr int MaxColors = 12;

        ColorSensor(I2CChannel port) : _sensor(port) {}
        bool begin();

        /** The detectable color closest to the measured one. */
        Color color();
        /** The measured hue, saturation and brightness. */
        Color hsv();
        /** Reflected light, 0 to 100 %. */
        int reflection();

        /** Which colors color() may return. Measure yours with hsv() for the best result. */
        void detectable_colors(std::initializer_list<Color> colors);
        /** Light readings that count as 0 % and 100 %. Read them with light() above black and white. */
        void reflection_range(float black, float white);
        /** Unscaled light reading. */
        float light();

    private:
        EvoRGBColorSensor _sensor;
        bool _ready = false;
        float _black = 0, _white = 1024;
        Color _colors[MaxColors] = {Color(0), Color(60), Color(120), Color(240), Color(0, 0, 100), Color(0, 0, 0)};
        int _count = 6;
        bool read(uint16_t (&rgbc)[4]);
    };

    /** Time-of-flight distance sensor on an I2C port. Used like a Pybricks UltrasonicSensor. */
    class DistanceSensor
    {
    public:
        DistanceSensor(I2CChannel port) : _sensor(port) {}
        bool begin();
        /** Distance in mm, or 2000 when nothing is in range. */
        int distance();

    private:
        EvoTOF _sensor;
        bool _ready = false;
    };

    /**
     * BNO055 orientation sensor on an I2C port. Used like hub.imu. Axes are those
     * printed on the sensor. robot.use_gyro(imu) makes a DriveBase steer by it.
     */
    class IMU : public EvoHeading
    {
    public:
        struct Tilt
        {
            float pitch, roll;
        };

        IMU(I2CChannel port) : _port(port) {}
        ~IMU();
        IMU(const IMU &) = delete;
        IMU &operator=(const IMU &) = delete;
        bool begin();

        /** True once the gyro is calibrated. Keep the robot still for a few seconds. */
        bool ready();
        /** True while the sensor does not rotate. */
        bool stationary();
        /** Degrees, clockwise positive, without wrapping at 360. Read it at least once per half turn. */
        float heading();
        void reset_heading(float angle = 0);
        Tilt tilt();
        /** deg/s around an axis. */
        float angular_velocity(Axis axis);
        /** mm/s² along an axis, including gravity. */
        float acceleration(Axis axis);

        /** Used by DriveBase: measures in the background from now on. */
        bool startHeading() override;
        bool latestHeading(double &degrees, uint32_t &us) override;

    private:
        I2CChannel _port;
        uint8_t _address = 0;
        Adafruit_BNO055 *_sensor = nullptr;
        float _last = 0;
        double _turned = 0, _offset = 0;
        uint32_t _measuredUs = 0;
        volatile bool _restarted = false;
        TaskHandle_t _task = nullptr;
        portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
        bool read(uint8_t reg, uint8_t *data, int size);
        bool vector(uint8_t reg, float scale, float (&v)[3]);
        bool measure();
        static void run(void *imu);
    };

    /** EV3 touch sensor on a LEGO sensor port of the EVOX1. */
    class TouchSensor
    {
    public:
        TouchSensor(SensorPort port) : _sensor(port) {}
        bool pressed() { return _sensor.getButton(); }

    private:
        ::EV3TouchSensor _sensor;
    };

    /** EV3 color sensor on a LEGO sensor port of the EVOX1. */
    class EV3ColorSensor
    {
    public:
        EV3ColorSensor(SensorPort port) : _sensor(port) {}
        bool begin();
        /** BLACK, BLUE, GREEN, YELLOW, RED, WHITE, BROWN or NONE. */
        Color color();
        int reflection();
        int ambient();

    private:
        ::EV3ColorSensor _sensor;
        bool _ready = false;
    };

    /** The three-button module on an analog pin. */
    class Buttons
    {
    public:
        Buttons(int pin) : _buttons(pin) {}
        /** Number of the pressed button, or 0. */
        int pressed() { return _buttons.getButtonPressed(); }
        bool pressed(int button) { return pressed() == button; }

    private:
        ::EvoTriButton _buttons;
    };
}

#endif
