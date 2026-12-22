/**
 * @file EvoHub.h
 * @brief Pybricks-style hub: light, speaker, screen, battery and button.
 */

#ifndef EVO_HUB_H
#define EVO_HUB_H

#include "EvoParameters.h"
#include "../EVOX1.h"
#include "../EvoX1EV2.h"
#include <vector>

namespace evo
{
    /** What the parts of the hub need from either board. */
    class HubBoard
    {
    public:
        virtual void rgb(uint8_t r, uint8_t g, uint8_t b) = 0;
        virtual void tone(uint32_t frequency, int duration) = 0;
        virtual void silence() = 0;
        virtual float volts() = 0;
        virtual EvoBoardDisplay &display() = 0;
    };

    class Light
    {
    public:
        explicit Light(HubBoard &board) : _board(board) {}
        void on(const Color &color);
        void off();
        /** Blinks in the background. Times in ms: {on, off, on, off, ...}. */
        void blink(const Color &color, std::initializer_list<uint32_t> durations);
        /** Shows colors in turn in the background, each for interval ms. */
        void animate(std::initializer_list<Color> colors, uint32_t interval);

    private:
        struct Step
        {
            Color color;
            uint32_t time;
        };
        HubBoard &_board;
        std::vector<Step> _steps;
        SemaphoreHandle_t _mutex = nullptr;
        TaskHandle_t _task = nullptr;
        size_t _index = 0;
        void show(const Color &color);
        void play(std::vector<Step> steps);
        bool lock();
        static void run(void *light);
    };

    class Speaker
    {
    public:
        explicit Speaker(HubBoard &board) : _board(board) {}
        /** Beeps for a time in ms. A negative duration keeps beeping until the next beep() or stop(). */
        void beep(int frequency = 500, int duration = 100);
        /** Notes such as "C4/4", "F#4/8", "G4/4." or "R/4". tempo is in beats per minute. */
        bool play_notes(std::initializer_list<const char *> notes, int tempo = 120);
        void stop() { _board.silence(); }

    private:
        HubBoard &_board;
    };

    /** The 128 x 64 OLED. The origin is at the top left. Every function shows its result at once. */
    class Screen
    {
    public:
        static constexpr int width = 128, height = 64;
        explicit Screen(HubBoard &board) : _board(board) {}
        void clear();
        /** Writes a line below the last one, and scrolls when the screen is full. */
        void print(const char *text);
        void print(const String &text) { print(text.c_str()); }
        template <typename T> void print(T value) { print(String(value)); }
        void draw_text(int x, int y, const char *text);
        void draw_text(int x, int y, const String &text) { draw_text(x, y, text.c_str()); }
        template <typename T> void draw_text(int x, int y, T value) { draw_text(x, y, String(value)); }
        void draw_pixel(int x, int y);
        void draw_line(int x1, int y1, int x2, int y2);
        void draw_box(int x1, int y1, int x2, int y2, int r = 0, bool fill = false);
        void draw_circle(int x, int y, int r, bool fill = false);

    private:
        static constexpr int LineHeight = 10, Lines = 6, Columns = 22;
        HubBoard &_board;
        char _text[Lines][Columns] = {};
        int _used = 0;
        U8G2 &start();
    };

    class Battery
    {
    public:
        explicit Battery(HubBoard &board) : _board(board) {}
        /** Millivolts, or 0 if the battery cannot be read. */
        int voltage();

    private:
        HubBoard &_board;
    };

    /** The EvoX1EV2 (EvolutionX1E V4.0). Call begin() first in setup(). */
    class Hub : private HubBoard
    {
    public:
        Hub() : light(*this), speaker(*this), screen(*this), battery(*this) {}
        /** Starts the board and its motor controller. */
        bool begin() { return board.begin(); }

        EvoX1EV2 board; /**< Everything else the board can do */
        Light light;
        Speaker speaker;
        Screen screen;
        Battery battery;

    private:
        void rgb(uint8_t r, uint8_t g, uint8_t b) override { board.setRGB(r, g, b); }
        void tone(uint32_t frequency, int duration) override { board.playTone(frequency, duration, true); }
        void silence() override { board.stopTone(); }
        float volts() override { return board.getBattery(); }
        EvoBoardDisplay &display() override { return board; }
    };

    /** The EVOX1. Motor and DriveBase do not work with this board. */
    class HubX1 : private HubBoard
    {
    public:
        class Button
        {
        public:
            explicit Button(EVOX1 &board) : _board(board) {}
            bool pressed() { return _board.getButton() == PRESSED; }

        private:
            EVOX1 &_board;
        };

        HubX1() : board(EVOX1::getInstance()), light(*this), speaker(*this), screen(*this), battery(*this), button(board) {}
        bool begin()
        {
            board.begin();
            return true;
        }

        EVOX1 &board; /**< Everything else the board can do */
        Light light;
        Speaker speaker;
        Screen screen;
        Battery battery;
        Button button; /**< Shares its pin with the light: reading it pauses the light */

    private:
        void rgb(uint8_t r, uint8_t g, uint8_t b) override { board.setRGB(r, g, b); }
        void tone(uint32_t frequency, int duration) override { board.playTone(frequency, duration, true); }
        void silence() override { board.stopTone(); }
        float volts() override { return board.getBattery(); }
        EvoBoardDisplay &display() override { return board; }
    };
}

#endif
