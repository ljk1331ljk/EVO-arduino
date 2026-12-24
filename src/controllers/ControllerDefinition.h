#ifndef EVO_CONTROLLER_DEFINITION_H
#define EVO_CONTROLLER_DEFINITION_H
#include <Arduino.h>
using EvoControllerId = uint8_t;

enum ButtonState
{
    PRESSED,
    RELEASED
};

namespace evolib
{
    /** The buttons on the board, from left to right. The one button of the X1E is CENTER. */
    struct Button
    {
        enum Name : uint8_t
        {
            LEFT = 1,
            CENTER = 2,
            RIGHT = 3
        };
    };
}

enum I2CChannel
{
    I2CUNDEFINED = -1,
    I2C1 = 0,
    I2C2 = 1,
    I2C3 = 2,
    I2C4 = 3,
    I2C5 = 4,
    I2C6 = 5,
    I2C7 = 6,
    I2C8 = 7
};

struct MotorPinDefinition
{
    uint8_t power1;
    uint8_t power2;
    uint8_t encoder1;
    uint8_t encoder2;
};

#endif
