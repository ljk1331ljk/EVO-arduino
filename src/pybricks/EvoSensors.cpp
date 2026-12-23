#include "EvoSensors.h"
#include "../helper/AdafruitSensors/Adafruit_BNO055.h"

namespace evolib
{
    // ------------------------------------------------------------ ColorSensor

    bool ColorSensor::begin()
    {
        I2CGuard guard;
        if (!_ready && (_ready = _sensor.begin()))
            delay(10); // the first measurement reads 0 until it is complete
        return _ready;
    }

    bool ColorSensor::read(uint16_t (&c)[4])
    {
        I2CGuard guard;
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
        I2CGuard guard;
        if (!_ready)
            _ready = _sensor.begin();
        return _ready;
    }

    int DistanceSensor::distance()
    {
        I2CGuard guard;
        const int mm = begin() ? _sensor.getDistance() : -1;
        return mm < 0 || mm > 2000 ? 2000 : mm;
    }

    // ------------------------------------------------------------ IMU

    IMU::~IMU()
    {
        I2CGuard guard; // the task is not reading now
        if (_task)
            vTaskDelete(_task);
        delete _sensor;
    }

    bool IMU::begin()
    {
        I2CGuard guard;
        if (_sensor)
            return true;
        auto &bus = I2CDevice::getInstance();
        bus.selectChannel(_port);
        // The module's address depends on how it is wired.
        _address = bus.isI2CConnected(BNO055_ADDRESS_A) ? BNO055_ADDRESS_A : BNO055_ADDRESS_B;
        if (!bus.isI2CConnected(_address))
            return false;
        auto *sensor = new Adafruit_BNO055(55, _address);
        // IMUPLUS mode leaves out the compass, which motors disturb.
        if (!sensor->begin(OPERATION_MODE_IMUPLUS))
        {
            delete sensor;
            return false;
        }
        _sensor = sensor;
        delay(50);
        float euler[3];
        if (vector(Adafruit_BNO055::VECTOR_EULER, 16, euler))
            _last = euler[0];
        return true;
    }

    // The Adafruit driver returns zeros when a reading fails, which looks like a valid heading.
    bool IMU::read(uint8_t reg, uint8_t *data, int size)
    {
        I2CGuard guard;
        if (!begin())
            return false;
        auto &bus = I2CDevice::getInstance();
        bus.selectChannel(_port);
        TwoWire &wire = bus.getBus();
        wire.beginTransmission(_address);
        wire.write(reg);
        if (wire.endTransmission(false) != 0 || wire.requestFrom(_address, uint8_t(size)) != size)
            return false;
        for (int i = 0; i < size; ++i)
            data[i] = wire.read();
        return true;
    }

    bool IMU::vector(uint8_t reg, float scale, float (&v)[3])
    {
        uint8_t raw[6];
        const bool good = read(reg, raw, 6);
        for (int i = 0; i < 3; ++i)
            v[i] = good ? int16_t(raw[2 * i] | raw[2 * i + 1] << 8) / scale : NAN;
        return good;
    }

    bool IMU::measure()
    {
        I2CGuard guard;
        float euler[3];
        if (!vector(Adafruit_BNO055::VECTOR_EULER, 16, euler))
            return false;
        const uint32_t now = micros();
        portENTER_CRITICAL(&_mux);
        _turned += remainderf(euler[0] - _last, 360);
        _measuredUs = now;
        portEXIT_CRITICAL(&_mux);
        _last = euler[0];
        return true;
    }

    void IMU::run(void *parameter)
    {
        IMU &imu = *static_cast<IMU *>(parameter);
        for (int i = 0;; ++i)
        {
            imu.measure();
            // After a power dip the sensor restarts with another heading and mode.
            uint8_t mode;
            if (i % 10 == 0 && imu.read(Adafruit_BNO055::BNO055_OPR_MODE_ADDR, &mode, 1) && (mode & 15) != OPERATION_MODE_IMUPLUS)
                imu._restarted = true;
            delay(10);
        }
    }

    bool IMU::startHeading()
    {
        if (_restarted)
        {
            // Set it up again. The heading continues from the last value.
            I2CGuard guard;
            delete _sensor;
            _sensor = nullptr;
            if (!begin())
                return false;
            _restarted = false;
        }
        if (!measure())
            return false;
        if (!_task && xTaskCreatePinnedToCore(run, "Evo gyro", 4096, this, 5, &_task, 1) != pdPASS)
            _task = nullptr;
        return _task;
    }

    bool IMU::latestHeading(double &degrees, uint32_t &us)
    {
        portENTER_CRITICAL(&_mux);
        degrees = _turned;
        us = _measuredUs;
        portEXIT_CRITICAL(&_mux);
        return !_restarted;
    }

    bool IMU::ready()
    {
        uint8_t status;
        return read(Adafruit_BNO055::BNO055_CALIB_STAT_ADDR, &status, 1) && (status >> 4 & 3) == 3;
    }

    bool IMU::stationary()
    {
        float rate[3];
        return vector(Adafruit_BNO055::VECTOR_GYROSCOPE, 16, rate) && fabsf(rate[0]) < 2 && fabsf(rate[1]) < 2 && fabsf(rate[2]) < 2;
    }

    float IMU::heading()
    {
        I2CGuard guard;
        return measure() ? _turned + _offset : NAN;
    }

    void IMU::reset_heading(float angle)
    {
        I2CGuard guard;
        if (measure())
            _offset = angle - _turned;
    }

    IMU::Tilt IMU::tilt()
    {
        float euler[3];
        vector(Adafruit_BNO055::VECTOR_EULER, 16, euler);
        return {euler[2], euler[1]};
    }

    float IMU::angular_velocity(Axis axis)
    {
        float rate[3];
        vector(Adafruit_BNO055::VECTOR_GYROSCOPE, 16, rate);
        return rate[int(axis)];
    }

    float IMU::acceleration(Axis axis)
    {
        float a[3];
        vector(Adafruit_BNO055::VECTOR_ACCELEROMETER, 100, a);
        return a[int(axis)] * 1000;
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
