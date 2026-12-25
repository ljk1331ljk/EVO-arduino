#ifndef EVO_CONTROLLER_H
#define EVO_CONTROLLER_H

#include <Arduino.h>
#include "ControllerDefinition.h"
#include "../helper/EvoBoardDisplay.h"

/** What every EVO board can do. The display functions are in EvoBoardDisplay. */
class EvoController : public EvoBoardDisplay
{
public:
    void begin();

    const char *getControllerName() const;
    /** The board that is saved on the board itself, such as "EvoX1EV2", or "" if none is. begin()
     * prints a warning if it is not the board of this program; call Serial.begin() first to see it. */
    String getSavedBoardName() const;
    EvoControllerId getControllerId() const;
    uint8_t getMotorCount() const;
    uint8_t getServoCount() const;
    uint8_t getGPIOCount() const;
    uint8_t getButtonCount() const;
    uint8_t getI2CChannelCount() const;

    bool hasRGBLed() const;
    bool hasDisplay() const;
    bool hasBuzzer() const;
    bool hasEV3SensorPorts() const;
    bool hasBatteryCharger() const;
    bool hasI2CMultiplexer() const;
    bool hasHC05() const;
    bool hasPWMMultiplexer() const;
    bool hasBootLed() const;
    bool hasShutdownPin() const;
    bool hasNSleepPin() const;

    float getBattery();
    float getTopBattery();
    float getBottomBattery();

    void waitForButton();
    void waitForPress(int debounceMs = 0);
    void waitForRelease(int debounceMs = 0);
    void waitForBump(int debounceMs = 0);
    void waitForPress(uint8_t buttonNumber, int debounceMs);
    void waitForRelease(uint8_t buttonNumber, int debounceMs);
    void waitForBump(uint8_t buttonNumber, int debounceMs);
    ButtonState getButton(uint8_t buttonNumber = 1);

    /** The same by name: Button::LEFT, Button::CENTER or Button::RIGHT. The button has to keep
     * its state for debounceMs. A button that the board does not have counts as released, and
     * waiting for it returns at once. */
    void waitForPress(evolib::Button::Name button, int debounceMs = 50);
    void waitForRelease(evolib::Button::Name button, int debounceMs = 50);
    void waitForBump(evolib::Button::Name button, int debounceMs = 50);
    ButtonState getButton(evolib::Button::Name button);

    void playTone(unsigned int frequency, int duration = -1, bool blocking = true);
    void stopTone();

    /** Color of the light on the board, 0 to 255 each. Boards without a light ignore it. */
    void setRGB(int r, int g, int b);
    /** Color of one light, numbered from 1. The other lights keep their color. On the EvoX1EV2,
     * with its text upright: 1 bottom left, 2 top left, 3 top right, 4 bottom right. */
    void setRGB(uint8_t number, int r, int g, int b);
    /** How many lights the board has: 4 on the EvoX1EV2. */
    uint8_t getRGBCount() const;
};

#endif
