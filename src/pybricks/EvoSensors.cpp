#include "EvoSensors.h"
#include "../helper/AdafruitSensors/Adafruit_BNO055.h"

namespace evo
{
    // ------------------------------------------------------------ ColorSensor

    bool ColorSensor::begin()
    {
        if (!_ready && (_ready = _sensor.begin()))
            delay(10); // the first measurement reads 0 until it is complete
        return _ready;
    }

    bool ColorSensor::read(uint16_t (&c)[4])
    {
        if (!begin())
            return false;
        _sensor.getRawRGBC(&c[0], &c[1], &c[2], &c[3]);
        return true;
    }

    float ColorSensor::light()
    {
        uint16_t c[4];
        return read(c) ? c[3] : NAN;
    }

    int ColorSensor::reflection()
    {
        const float now = light();
        return isnan(now) ? 0 : lroundf(constrain((now - _black) / (_white - _black) * 100, 0.f, 100.f));
    }

    void ColorSensor::reflection_range(float black, float white)
    {
        if (white - black < 1)
            return;
        _black = black;
        _white = white;
    }

    Color ColorSensor::hsv()
    {
        uint16_t c[4];
        if (!read(c))
            return Color::NONE;
        const float r = c[0], g = c[1], b = c[2], top = fmaxf(r, fmaxf(g, b)), spread = top - fminf(r, fminf(g, b));
        float hue = 0;
        if (spread > 0)
        {
            hue = top == r ? 60 * (g - b) / spread : top == g ? 120 + 60 * (b - r) / spread : 240 + 60 * (r - g) / spread;
            if (hue < 0)
                hue += 360;
        }
        return Color(hue, top > 0 ? spread / top * 100 : 0, constrain((c[3] - _black) / (_white - _black) * 100, 0.f, 100.f));
    }

    void ColorSensor::detectable_colors(std::initializer_list<Color> colors)
    {
        int n = 0;
        for (const Color &color : colors)
            if (n < MaxColors)
                _colors[n++] = color;
        if (n)
            _count = n;
    }

    Color ColorSensor::color()
    {
        // Distance in the color cone: hue matters less the grayer or darker a color is.
        auto place = [](const Color &c, float (&p)[3]) {
            const float chroma = c.s * c.v / 10000;
            p[0] = chroma * cosf(c.h * DEG_TO_RAD);
            p[1] = chroma * sinf(c.h * DEG_TO_RAD);
            p[2] = c.v / 100;
        };
        float seen[3], known[3], best = INFINITY;
        place(hsv(), seen);
        Color result = Color::NONE;
        for (int i = 0; i < _count; ++i)
        {
            place(_colors[i], known);
            float distance = 0;
            for (int k = 0; k < 3; ++k)
                distance += (seen[k] - known[k]) * (seen[k] - known[k]);
            if (distance < best)
            {
                best = distance;
                result = _colors[i];
            }
        }
        return result;
    }

    // ------------------------------------------------------------ DistanceSensor

    bool DistanceSensor::begin()
    {
        if (!_ready)
            _ready = _sensor.begin();
        return _ready;
    }

    int DistanceSensor::distance()
    {
        const int mm = begin() ? _sensor.getDistance() : -1;
        return mm < 0 || mm > 2000 ? 2000 : mm;
    }

    // ------------------------------------------------------------ IMU

    IMU::~IMU() { delete _sensor; }

    bool IMU::select()
    {
        if (!begin())
            return false;
        I2CDevice::getInstance().selectChannel(_port);
        return true;
    }

    bool IMU::begin()
    {
        if (_sensor)
            return true;
        auto &bus = I2CDevice::getInstance();
        bus.selectChannel(_port);
        // The module's address depends on how it is wired.
        const uint8_t address = bus.isI2CConnected(BNO055_ADDRESS_A) ? BNO055_ADDRESS_A : BNO055_ADDRESS_B;
        if (!bus.isI2CConnected(address))
            return false;
        auto *sensor = new Adafruit_BNO055(55, address);
        // IMUPLUS mode leaves out the compass, which motors disturb.
        if (!sensor->begin(OPERATION_MODE_IMUPLUS))
        {
            delete sensor;
            return false;
        }
        _sensor = sensor;
        delay(50);
        _last = _sensor->getVector(Adafruit_BNO055::VECTOR_EULER).x();
        return true;
    }

    bool IMU::ready()
    {
        uint8_t system = 0, gyro = 0, accel = 0, mag = 0;
        if (select())
            _sensor->getCalibration(&system, &gyro, &accel, &mag);
        return gyro == 3;
    }

    bool IMU::stationary()
    {
        if (!select())
            return false;
        const auto rate = _sensor->getVector(Adafruit_BNO055::VECTOR_GYROSCOPE);
        return fabs(rate.x()) < 2 && fabs(rate.y()) < 2 && fabs(rate.z()) < 2;
    }

    float IMU::heading()
    {
        if (!select())
            return NAN;
        const float now = _sensor->getVector(Adafruit_BNO055::VECTOR_EULER).x();
        _turned += remainderf(now - _last, 360);
        _last = now;
        return _turned + _offset;
    }

    void IMU::reset_heading(float angle)
    {
        const float now = heading();
        if (!isnan(now))
            _offset += angle - now;
    }

    IMU::Tilt IMU::tilt()
    {
        if (!select())
            return {NAN, NAN};
        const auto euler = _sensor->getVector(Adafruit_BNO055::VECTOR_EULER);
        return {float(euler.z()), float(euler.y())};
    }

    float IMU::angular_velocity(Axis axis)
    {
        return select() ? _sensor->getVector(Adafruit_BNO055::VECTOR_GYROSCOPE)[int(axis)] : NAN;
    }

    float IMU::acceleration(Axis axis)
    {
        return select() ? _sensor->getVector(Adafruit_BNO055::VECTOR_ACCELEROMETER)[int(axis)] * 1000 : NAN;
    }

    // ------------------------------------------------------------ EV3 color sensor

    bool EV3ColorSensor::begin()
    {
        if (!_ready)
            _ready = _sensor.begin();
        return _ready;
    }

    Color EV3ColorSensor::color()
    {
        if (!begin())
            return Color::NONE;
        switch (static_cast<EV3ColorSensorColor>(_sensor.getColor()))
        {
        case EV3ColorSensorColor::COLOR_BLACK: return Color::BLACK;
        case EV3ColorSensorColor::COLOR_BLUE: return Color::BLUE;
        case EV3ColorSensorColor::COLOR_GREEN: return Color::GREEN;
        case EV3ColorSensorColor::COLOR_YELLOW: return Color::YELLOW;
        case EV3ColorSensorColor::COLOR_RED: return Color::RED;
        case EV3ColorSensorColor::COLOR_WHITE: return Color::WHITE;
        case EV3ColorSensorColor::COLOR_BROWN: return Color::BROWN;
        default: return Color::NONE;
        }
    }

    int EV3ColorSensor::reflection() { return begin() ? _sensor.getReflection() : 0; }
    int EV3ColorSensor::ambient() { return begin() ? _sensor.getAmbient() : 0; }
}
