#include "EvoHub.h"

namespace evolib
{
    // ------------------------------------------------------------ Light

    bool Light::lock()
    {
        if (!_mutex)
            _mutex = xSemaphoreCreateMutex();
        return _mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE;
    }

    void Light::show(const Color &color)
    {
        uint8_t r, g, b;
        color.rgb(r, g, b);
        _board.setRGB(r, g, b);
    }

    void Light::on(const Color &color)
    {
        if (!lock())
            return;
        _steps.clear();
        show(color);
        xSemaphoreGive(_mutex);
    }

    void Light::on(const Color &color, int number)
    {
        if (number < 1 || number > _board.getRGBCount() || !lock())
            return;
        _steps.clear();
        uint8_t r, g, b;
        color.rgb(r, g, b);
        _board.setRGB(number, r, g, b);
        xSemaphoreGive(_mutex);
    }

    void Light::off() { on(Color::NONE); }

    void Light::blink(const Color &color, std::initializer_list<uint32_t> durations)
    {
        std::vector<Step> steps;
        bool lit = true;
        for (uint32_t time : durations)
        {
            steps.push_back({lit ? color : Color::NONE, time});
            lit = !lit;
        }
        play(steps);
    }

    void Light::animate(std::initializer_list<Color> colors, uint32_t interval)
    {
        std::vector<Step> steps;
        for (const Color &color : colors)
            steps.push_back({color, interval});
        play(steps);
    }

    void Light::play(std::vector<Step> steps)
    {
        if (!lock())
            return;
        _steps.swap(steps);
        _index = 0;
        if (!_task && !_steps.empty() && xTaskCreate(run, "Evo light", 3072, this, 1, &_task) != pdPASS)
            _task = nullptr;
        xSemaphoreGive(_mutex);
        if (_task)
            xTaskNotifyGive(_task);
    }

    void Light::run(void *parameter)
    {
        Light &light = *static_cast<Light *>(parameter);
        for (;;)
        {
            uint32_t time = 0;
            if (light.lock())
            {
                if (!light._steps.empty())
                {
                    const Step &step = light._steps[light._index % light._steps.size()];
                    light._index = (light._index + 1) % light._steps.size();
                    light.show(step.color);
                    time = max<uint32_t>(step.time, 10);
                }
                xSemaphoreGive(light._mutex);
            }
            ulTaskNotifyTake(pdTRUE, time ? pdMS_TO_TICKS(time) : portMAX_DELAY);
        }
    }

    // ------------------------------------------------------------ Speaker

    void Speaker::beep(int frequency, int duration)
    {
        if (duration < 0)
            _board.playTone(constrain(frequency, 64, 24000));
        else if (duration > 0)
            _board.playTone(constrain(frequency, 64, 24000), duration);
    }

    bool Speaker::play_notes(std::initializer_list<const char *> notes, int tempo)
    {
        static const int8_t steps[] = {9, 11, 0, 2, 4, 5, 7}; // A to G above C
        if (tempo < 1)
            return false;
        for (const char *p : notes)
        {
            const char letter = toupper(*p++);
            int frequency = 0;
            if (letter >= 'A' && letter <= 'G')
            {
                int step = steps[letter - 'A'];
                if (*p == '#') { ++step; ++p; }
                else if (*p == 'b') { --step; ++p; }
                if (*p < '2' || *p > '8')
                    return false;
                step += (*p++ - '4') * 12;
                frequency = lroundf(261.63f * powf(2, step / 12.f));
            }
            else if (letter != 'R')
                return false;
            if (*p++ != '/')
                return false;
            const int size = strtol(p, const_cast<char **>(&p), 10);
            if (size < 1)
                return false;
            uint32_t time = 240000 / tempo / size;
            if (*p == '.') { time = time * 3 / 2; ++p; }
            // A short pause separates notes, unless they are tied with _.
            const uint32_t gap = *p == '_' ? 0 : time / 8;
            if (frequency)
                _board.playTone(frequency, time - gap);
            else
                delay(time - gap);
            delay(gap);
        }
        return true;
    }

    // ------------------------------------------------------------ Screen

    U8G2 &Screen::start()
    {
        EvoBoardDisplay &d = _board;
        d.selectDisplay();
        d.setFontSize(8);
        return d.display;
    }

    void Screen::clear()
    {
        I2CGuard guard;
        U8G2 &d = start();
        _used = 0;
        d.clearBuffer();
        d.sendBuffer();
    }

    void Screen::print(const char *text)
    {
        if (_used == Lines)
        {
            memmove(_text[0], _text[1], sizeof _text - sizeof _text[0]);
            --_used;
        }
        strlcpy(_text[_used++], text, Columns);
        I2CGuard guard;
        U8G2 &d = start();
        d.clearBuffer();
        for (int i = 0; i < _used; ++i)
            d.drawStr(0, i * LineHeight, _text[i]);
        d.sendBuffer();
    }

    void Screen::draw_text(int x, int y, const char *text)
    {
        I2CGuard guard;
        U8G2 &d = start();
        // Replace what was there instead of drawing over it.
        d.setDrawColor(0);
        d.drawBox(x, y, d.getStrWidth(text), LineHeight);
        d.setDrawColor(1);
        d.drawStr(x, y, text);
        d.sendBuffer();
    }

    void Screen::draw_pixel(int x, int y)
    {
        I2CGuard guard;
        U8G2 &d = start();
        d.drawPixel(x, y);
        d.sendBuffer();
    }

    void Screen::draw_line(int x1, int y1, int x2, int y2)
    {
        I2CGuard guard;
        U8G2 &d = start();
        d.drawLine(x1, y1, x2, y2);
        d.sendBuffer();
    }

    void Screen::draw_box(int x1, int y1, int x2, int y2, int r, bool fill)
    {
        const int x = min(x1, x2), y = min(y1, y2), w = abs(x2 - x1) + 1, h = abs(y2 - y1) + 1;
        r = constrain(r, 0, max(0, (min(w, h) - 2) / 2));
        I2CGuard guard;
        U8G2 &d = start();
        if (fill)
            r ? d.drawRBox(x, y, w, h, r) : d.drawBox(x, y, w, h);
        else
            r ? d.drawRFrame(x, y, w, h, r) : d.drawFrame(x, y, w, h);
        d.sendBuffer();
    }

    void Screen::draw_circle(int x, int y, int r, bool fill)
    {
        I2CGuard guard;
        U8G2 &d = start();
        fill ? d.drawDisc(x, y, r) : d.drawCircle(x, y, r);
        d.sendBuffer();
    }

    // ------------------------------------------------------------ Buttons

    PressedButtons HubButtons::pressed()
    {
        uint8_t bits = 0;
        for (Button::Name button : {Button::LEFT, Button::CENTER, Button::RIGHT})
            if (pressed(button))
                bits |= 1 << button;
        return PressedButtons(bits);
    }

    // ------------------------------------------------------------ Battery

    int Battery::voltage()
    {
        const float volts = _board.getBattery();
        return isnan(volts) ? 0 : lroundf(volts * 1000);
    }
}
