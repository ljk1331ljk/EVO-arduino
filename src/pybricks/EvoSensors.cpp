#include "EvoSensors.h"

namespace evolib
{
    // ------------------------------------------------------------ EvoColorSensor

    bool EvoColorSensor::begin()
    {
        I2CGuard guard;
        if (!_ready && (_ready = _sensor.begin()))
            delay(10); // the first measurement reads 0 until it is complete
        return _ready;
    }

    bool EvoColorSensor::read(uint16_t (&c)[4])
    {
        I2CGuard guard;
        if (!begin())
            return false;
        _sensor.getRawRGBC(&c[0], &c[1], &c[2], &c[3]);
        return true;
    }

    float EvoColorSensor::light()
    {
        uint16_t c[4];
        return read(c) ? c[3] : NAN;
    }

    int EvoColorSensor::reflection()
    {
        const float now = light();
        return isnan(now) ? 0 : lroundf(constrain((now - _black) / (_white - _black) * 100, 0.f, 100.f));
    }

    void EvoColorSensor::reflection_range(float black, float white)
    {
        if (white - black < 1)
            return;
        _black = black;
        _white = white;
    }

    Color EvoColorSensor::hsv()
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

    void EvoColorSensor::detectable_colors(std::initializer_list<Color> colors)
    {
        int n = 0;
        for (const Color &color : colors)
            if (n < MaxColors)
                _colors[n++] = color;
        if (n)
            _count = n;
    }

    Color EvoColorSensor::color()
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
