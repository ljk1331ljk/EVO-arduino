/**
 * @file EvoHub.h
 * @brief Pybricks-style hub: light, speaker, screen, battery and buttons.
 */

#ifndef EVO_HUB_H
#define EVO_HUB_H

#include "EvoParameters.h"
#include "../controllers/SelectedController.h"
#include "../EvoX1EV2.h"
#include <vector>

namespace evolib
{
    class Light
    {
    public:
        explicit Light(SelectedEvoController &board) : _board(board) {}
        void on(const Color &color);
        /** One light, numbered from 1: the EvoX1EV2 has 4. The others keep their color. */
        void on(const Color &color, int number);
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
        SelectedEvoController &_board;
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
        explicit Speaker(SelectedEvoController &board) : _board(board) {}
        /** Beeps for a time in ms. A negative duration keeps beeping until the next beep() or stop(). */
        void beep(int frequency = 500, int duration = 100);
        /** Notes such as "C4/4", "F#4/8", "G4/4." or "R/4". tempo is in beats per minute. */
        bool play_notes(std::initializer_list<const char *> notes, int tempo = 120);
        void stop() { _board.stopTone(); }

    private:
        SelectedEvoController &_board;
    };

    /** The 128 x 64 OLED. The origin is at the top left. Every function shows its result at once. */
    class Screen
    {
    public:
        static constexpr int width = 128, height = 64;
        explicit Screen(SelectedEvoController &board) : _board(board) {}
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
        SelectedEvoController &_board;
        char _text[Lines][Columns] = {};
        int _used = 0;
        U8G2 &start();
    };

    class Battery
    {
    public:
        explicit Battery(SelectedEvoController &board) : _board(board) {}
        /** Millivolts, or 0 if the battery cannot be read. */
        int voltage();

    private:
        SelectedEvoController &_board;
    };

    /** Which buttons are pressed. */
    class PressedButtons
    {
    public:
        explicit PressedButtons(uint8_t bits = 0) : _bits(bits) {}
        bool contains(Button::Name button) const { return _bits & (1 << button); }
        bool empty() const { return !_bits; }
        bool operator==(const PressedButtons &other) const { return _bits == other._bits; }
        bool operator!=(const PressedButtons &other) const { return _bits != other._bits; }

    private:
        uint8_t _bits;
    };

    /** The buttons on the board: LEFT, CENTER and RIGHT on the X1P and the EvoX1EV2, CENTER on
     * the X1E. There the button shares its pin with the light: reading it pauses the light. */
    class HubButtons
    {
    public:
        explicit HubButtons(SelectedEvoController &board) : _board(board) {}
        /** All buttons that are pressed now, for example hub.buttons.pressed().contains(Button::LEFT). */
        PressedButtons pressed();
        /** Whether this button is pressed now. */
        bool pressed(Button::Name button) { return _board.getButton(button) == PRESSED; }

    private:
        SelectedEvoController &_board;
    };

    /** The board that the program is built for. Call begin() first in setup(). */
    class Hub
    {
    public:
        Hub() : light(board), speaker(board), screen(board), battery(board), buttons(board) {}
        /** Starts the board. False if the motor controller of an EvoX1EV2 does not answer. */
        bool begin() { return started(board); }

        SelectedEvoController board; /**< Everything else the board can do */
        Light light;
        Speaker speaker;
        Screen screen;
        Battery battery;
        HubButtons buttons;

    private:
        static bool started(EvoX1EV2 &b) { return b.begin(); }
        static bool started(EvoController &b)
        {
            b.begin();
            return true;
        }
    };
}

#endif
