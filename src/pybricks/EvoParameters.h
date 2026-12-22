/**
 * @file EvoParameters.h
 * @brief Pybricks-style parameters and tools: Stop, Direction, Color, wait() and StopWatch.
 */

#ifndef EVO_PARAMETERS_H
#define EVO_PARAMETERS_H

#include <Arduino.h>

namespace evo
{
    /** What a motor does after a move. */
    enum class Stop
    {
        COAST, /**< Turn freely */
        BRAKE, /**< Resist being turned */
        HOLD   /**< Return to the target when pushed away */
    };

    /** Which way a motor turns for a positive speed. */
    enum class Direction
    {
        CLOCKWISE,
        COUNTERCLOCKWISE
    };

    enum class Axis
    {
        X,
        Y,
        Z
    };

    /** One value for both, or {acceleration, deceleration}. */
    struct Acceleration
    {
        float accel, decel;
        Acceleration(float both) : accel(both), decel(both) {}
        Acceleration(float acceleration, float deceleration) : accel(acceleration), decel(deceleration) {}
    };

    /** A light or surface color. */
    struct Color
    {
        float h; /**< Hue, 0 to 359 degrees */
        float s; /**< Saturation, 0 to 100 % */
        float v; /**< Brightness, 0 to 100 % */

        constexpr Color(float hue = 0, float saturation = 100, float brightness = 100) : h(hue), s(saturation), v(brightness) {}
        bool operator==(const Color &other) const { return h == other.h && s == other.s && v == other.v; }
        bool operator!=(const Color &other) const { return !(*this == other); }
        /** Changes the brightness, for example Color::RED * 0.5. */
        Color operator*(float scale) const { return Color(h, s, constrain(v * scale, 0.f, 100.f)); }
        /** Converts to 0..255 per channel. */
        void rgb(uint8_t &red, uint8_t &green, uint8_t &blue) const;
        /** "RED", "GREEN", ... or "CUSTOM". */
        const char *name() const;

        static const Color RED, ORANGE, YELLOW, GREEN, CYAN, BLUE, VIOLET, MAGENTA, WHITE, GRAY, BLACK, BROWN, NONE;
    };

    /** Pauses the program for a time in milliseconds. */
    inline void wait(uint32_t time) { delay(time); }

    /** Measures time in milliseconds. */
    class StopWatch
    {
    public:
        StopWatch() : _start(millis()) {}
        uint32_t time() const { return _running ? millis() - _start : _stopped; }
        void pause()
        {
            _stopped = time();
            _running = false;
        }
        void resume()
        {
            if (_running)
                return;
            _start = millis() - _stopped;
            _running = true;
        }
        /** Back to 0. Keeps running or stays paused. */
        void reset()
        {
            _start = millis();
            _stopped = 0;
        }

    private:
        uint32_t _start, _stopped = 0;
        bool _running = true;
    };
}

#endif
