/**
 * @file EVOX1.h
 * @brief Singleton class for managing the EVOX1 controller's peripherals.
 */

#ifndef EVOX1_H
#define EVOX1_H
#include <Arduino.h>
#include "helper/EvoBoardDisplay.h"
#include <helper/X1pins.h>
#include <helper/Tones.h>
#include <helper/EvoI2CDevice.h>
#include <helper/EvoPWMDriver.h>
#include <helper/EvoBQ25887.h>
#include "helper/AdafruitSensors/Adafruit_NeoPixel.h"
#include <helper/U8g2/U8g2lib.h>

/**
 * @enum ButtonState
 * @brief Enumeration of different button states.
 */
enum ButtonState
{
    PRESSED,
    RELEASED,
};

/**
 * @enum PinState
 * @brief Enumeration of the state of multiplexed button/rgb led pin
 */
enum PinState
{
    BUTTON_STATE,
    RGB_LED_STATE
};

/**
 * @class EVOX1
 * @brief Manages the EVOX1 controller, handling display, battery, I2C, buttons, and RGB functions.
 *
 * This class implements a singleton pattern to ensure only one instance is created.
 */
class EVOX1 : public EvoBoardDisplay
{
private:
    /**
     * @brief RGB LED instance using Adafruit NeoPixel.
     */
    Adafruit_NeoPixel rgb;

    /**
     * @brief Initial of pin state of the multiplexed pin
     */
    PinState pinState = RGB_LED_STATE;

    /**
     * @brief Deleted copy constructor to prevent copying.
     */
    EVOX1(const EVOX1 &) = delete;

    /**
     * @brief Deleted assignment operator to prevent assignment.
     */
    EVOX1 &operator=(const EVOX1 &) = delete;

    /**
     * @brief Singleton instance of I2CDevice.
     */
    I2CDevice &i2CDevice = I2CDevice::getInstance();

    /**
     * @brief Singleton instance of EvoPWMDriver.
     */
    EvoPWMDriver &evoPWMDriver = EvoPWMDriver::getInstance();

public:
    /**
     * @brief Gets the singleton instance of EVOX1.
     */
    EVOX1() : rgb(1, PIXEL_PIN, NEO_GRBW + NEO_KHZ800)
    {
    }

    /**
     * @brief Gets the singleton instance of EVOX1.
     * @return Reference to the singleton instance.
     */
    static EVOX1 &getInstance()
    {
        static EVOX1 instance;
        return instance;
    }

    /**
     * @brief Battery charger instance.
     */
    EvoBQ25887 charger = EvoBQ25887();

    /**
     * @brief Initializes the EVOX1 board and its peripherals.
     */
    void begin();

    // === Battery Functions ===

    /**
     * @brief Gets the voltage of the top battery.
     * @return The voltage of the top battery in volts.
     */
    float getTopBattery();

    /**
     * @brief Gets the voltage of the bottom battery.
     * @return The voltage of the bottom battery in volts.
     */
    float getBottomBattery();

    /**
     * @brief Gets the combined battery voltage.
     * @return The total battery voltage in volts.
     */
    float getBattery();

    // === Button Functions ===

    /**
     * @brief Waits for a button press and release before continuing execution. (To be deprecated, use waitForBumped(int debouncems))
     */
    void waitForButton();

    /**
     * @brief Waits for a button press before continuing execution.
     * @param debouncems delay in milliseconds after button is pressed.
     */
    void waitForPress(int debouncems = 0);

    /**
     * @brief Waits for a button released before continuing execution.
     * @param debouncems delay in milliseconds after button is released.
     */
    void waitForRelease(int debouncems = 0);

    /**
     * @brief Waits for a button press and release before continuing execution.
     * @param debouncems delay in milliseconds after button is pressed and button is released.
     */
    void waitForBump(int debouncems = 0);

    /**
     * @brief Gets the state of the button.
     * @return The state of the button. PRESSED or RELEASED.
     */
    ButtonState getButton();

    // === Buzzer Functions ===

    /**
     * @brief Plays a tone on the buzzer.
     * @param frequency The frequency of the tone in Hz.
     * @param duration The duration of the tone in milliseconds. If -1, plays indefinitely until stopped.
     * @param blocking If true, the program waits for the tone to complete playing. Default is true.
     * @note If duration is -1, you must call stopTone() to stop the tone.
     * @see stopTone()
     */
    void playTone(uint frequency, int duration = -1, bool blocking = true);

    /**
     * @brief Stops the currently playing tone on the buzzer.
     */
    void stopTone();

    // === RGB LED Functions ===

    /**
     * @brief Sets the color of the RGB LED.
     * @param r Red intensity (0-255).
     * @param g Green intensity (0-255).
     * @param b Blue intensity (0-255).
     */
    void setRGB(int r, int g, int b);
};

#endif // EVOX1_H
