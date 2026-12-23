#include "EvoParameters.h"

namespace evolib
{
    const Color Color::RED(0), Color::ORANGE(30), Color::YELLOW(60), Color::GREEN(120), Color::CYAN(180), Color::BLUE(240),
        Color::VIOLET(270), Color::MAGENTA(300), Color::WHITE(0, 0, 100), Color::GRAY(0, 0, 50), Color::BLACK(0, 0, 10),
        Color::BROWN(30, 100, 50), Color::NONE(0, 0, 0);

    void Color::rgb(uint8_t &red, uint8_t &green, uint8_t &blue) const
    {
        const float hue = fmodf(fmodf(h, 360) + 360, 360) / 60, top = constrain(v, 0.f, 100.f) * 2.55f;
        const float chroma = top * constrain(s, 0.f, 100.f) / 100, mid = chroma * (1 - fabsf(fmodf(hue, 2) - 1));
        float r = 0, g = 0, b = 0;
        switch (int(hue))
        {
        case 0: r = chroma; g = mid; break;
        case 1: r = mid; g = chroma; break;
        case 2: g = chroma; b = mid; break;
        case 3: g = mid; b = chroma; break;
        case 4: r = mid; b = chroma; break;
        default: r = chroma; b = mid; break;
        }
        const float base = top - chroma;
        red = lroundf(r + base);
        green = lroundf(g + base);
        blue = lroundf(b + base);
    }

    const char *Color::name() const
    {
        static const struct { const Color &color; const char *name; } names[] = {
            {RED, "RED"}, {ORANGE, "ORANGE"}, {YELLOW, "YELLOW"}, {GREEN, "GREEN"}, {CYAN, "CYAN"}, {BLUE, "BLUE"}, {VIOLET, "VIOLET"},
            {MAGENTA, "MAGENTA"}, {WHITE, "WHITE"}, {GRAY, "GRAY"}, {BLACK, "BLACK"}, {BROWN, "BROWN"}, {NONE, "NONE"}};
        for (const auto &entry : names)
            if (entry.color == *this)
                return entry.name;
        return "CUSTOM";
    }
}
