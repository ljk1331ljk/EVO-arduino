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

    void playTone(unsigned int frequency, int duration = -1, bool blocking = true);
    void stopTone();

    /** Color of the light on the board, 0 to 255 each. Boards without a light ignore it. */
    void setRGB(int r, int g, int b);
};

#endif
