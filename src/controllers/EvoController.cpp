#include "EvoController.h"
#include "SelectedController.h"
#include "../helper/EvoBQ25887.h"
#include "../helper/EvoPWMDriver.h"
#include "../helper/AdafruitSensors/Adafruit_NeoPixel.h"
#include <Wire.h>

namespace
{
EvoBQ25887 &batteryCharger()
{
    static EvoBQ25887 charger;
    return charger;
}

// The X1E has its light and its button on one pin.
bool buttonPinUsedByLight = false;

template <typename Board>
void showRGB(int r, int g, int b)
{
    if constexpr (Board::HAS_RGB_LED)
    {
        static Adafruit_NeoPixel light(Board::PIXEL_COUNT, Board::PIXEL_PIN, Board::PIXEL_TYPE);
        static bool begun = false;
        if (!begun)
            light.begin();
        begun = true;
        buttonPinUsedByLight = Board::PIXEL_PIN == Board::buttonPin(0);
        light.fill(light.Color(r, g, b));
        light.show();
    }
}

template <typename Board>
void initializeOptionalPins()
{
    if constexpr (Board::HAS_BOOT_LED)
    {
        pinMode(Board::BOOT_LED_PIN, OUTPUT);
    }
}

template <typename Board>
void initializePowerControlPins()
{
    if constexpr (Board::HAS_NSLEEP_PIN)
        Board::enableMotorDriver();

    if constexpr (Board::HAS_SHUTDOWN_PIN)
    {
        // Preload HIGH before enabling output mode to avoid a LOW pulse.
        digitalWrite(Board::SHUTDOWN_PIN, HIGH);
        pinMode(Board::SHUTDOWN_PIN, OUTPUT);
    }
}

bool getOnboardButtonPin(uint8_t buttonNumber, uint8_t &pin)
{
    if (buttonNumber == 0 || buttonNumber > SelectedEvoController::BUTTON_COUNT)
        return false;

    pin = SelectedEvoController::buttonPin(buttonNumber - 1);
    if (buttonPinUsedByLight)
    {
        pinMode(pin, INPUT_PULLUP);
        buttonPinUsedByLight = false;
    }
    return true;
}
}

void EvoController::begin()
{
    initializePowerControlPins<SelectedEvoController>();

    Wire.begin(SelectedEvoController::SDA0_PIN, SelectedEvoController::SCL0_PIN);
    Wire1.begin(SelectedEvoController::SDA1_PIN, SelectedEvoController::SCL1_PIN);

    if constexpr (SelectedEvoController::HAS_PWM_MULTIPLEXER)
    {
        EvoPWMDriver::getInstance().begin();
    }

    if constexpr (SelectedEvoController::HAS_BATTERY_CHARGER)
    {
        batteryCharger().begin();
    }

    initializeOptionalPins<SelectedEvoController>();
    for (uint8_t button = 0; button < SelectedEvoController::BUTTON_COUNT; ++button)
    {
        pinMode(SelectedEvoController::buttonPin(button), INPUT_PULLUP);
    }
    if constexpr (SelectedEvoController::HAS_DISPLAY)
        beginDisplay();
    setRGB(0, 0, 0);
}

void evoLibraryBuiltForThisBoard() {}

const char *EvoController::getControllerName() const { return SelectedEvoController::NAME; }
EvoControllerId EvoController::getControllerId() const { return SelectedEvoController::ID; }
uint8_t EvoController::getMotorCount() const { return SelectedEvoController::MOTOR_COUNT; }
uint8_t EvoController::getServoCount() const { return SelectedEvoController::SERVO_COUNT; }
uint8_t EvoController::getGPIOCount() const { return SelectedEvoController::GPIO_COUNT; }
uint8_t EvoController::getButtonCount() const { return SelectedEvoController::BUTTON_COUNT; }
uint8_t EvoController::getI2CChannelCount() const { return SelectedEvoController::I2C_CHANNEL_COUNT; }

bool EvoController::hasRGBLed() const { return SelectedEvoController::HAS_RGB_LED; }
bool EvoController::hasDisplay() const { return SelectedEvoController::HAS_DISPLAY; }
bool EvoController::hasBuzzer() const { return SelectedEvoController::HAS_BUZZER; }
bool EvoController::hasEV3SensorPorts() const { return SelectedEvoController::HAS_EV3_SENSOR_PORTS; }
bool EvoController::hasBatteryCharger() const { return SelectedEvoController::HAS_BATTERY_CHARGER; }
bool EvoController::hasI2CMultiplexer() const { return SelectedEvoController::HAS_I2C_MULTIPLEXER; }
bool EvoController::hasHC05() const { return SelectedEvoController::HAS_HC05; }
bool EvoController::hasPWMMultiplexer() const { return SelectedEvoController::HAS_PWM_MULTIPLEXER; }
bool EvoController::hasBootLed() const { return SelectedEvoController::HAS_BOOT_LED; }
bool EvoController::hasShutdownPin() const { return SelectedEvoController::HAS_SHUTDOWN_PIN; }
bool EvoController::hasNSleepPin() const { return SelectedEvoController::HAS_NSLEEP_PIN; }

float EvoController::getBattery()
{
    if constexpr (SelectedEvoController::HAS_BATTERY_CHARGER)
    {
        batteryCharger().wdReset();
        batteryCharger().setADC_EN(true);
        batteryCharger().pollAllRegs();
        return batteryCharger().getADC_VBAT();
    }
    return 0.0f;
}

float EvoController::getTopBattery()
{
    if constexpr (SelectedEvoController::HAS_BATTERY_CHARGER)
    {
        batteryCharger().wdReset();
        batteryCharger().setADC_EN(true);
        batteryCharger().pollAllRegs();
        return batteryCharger().getADC_VCELLTOP();
    }
    return 0.0f;
}

float EvoController::getBottomBattery()
{
    if constexpr (SelectedEvoController::HAS_BATTERY_CHARGER)
    {
        batteryCharger().wdReset();
        batteryCharger().setADC_EN(true);
        batteryCharger().pollAllRegs();
        return batteryCharger().getADC_VCELLBOT();
    }
    return 0.0f;
}

void EvoController::waitForButton()
{
    waitForBump(1, 0);
}

void EvoController::waitForPress(int debounceMs)
{
    waitForPress(1, debounceMs);
}

void EvoController::waitForRelease(int debounceMs)
{
    waitForRelease(1, debounceMs);
}

void EvoController::waitForBump(int debounceMs)
{
    waitForBump(1, debounceMs);
}

void EvoController::waitForPress(uint8_t buttonNumber, int debounceMs)
{
    uint8_t pin;
    if (!getOnboardButtonPin(buttonNumber, pin))
        return;

    while (digitalRead(pin) != LOW)
    {
    }
    delay(debounceMs);
}

void EvoController::waitForRelease(uint8_t buttonNumber, int debounceMs)
{
    uint8_t pin;
    if (!getOnboardButtonPin(buttonNumber, pin))
        return;

    while (digitalRead(pin) == LOW)
    {
    }
    delay(debounceMs);
}

void EvoController::waitForBump(uint8_t buttonNumber, int debounceMs)
{
    waitForPress(buttonNumber, debounceMs);
    waitForRelease(buttonNumber, debounceMs);
}

ButtonState EvoController::getButton(uint8_t buttonNumber)
{
    uint8_t pin;
    if (!getOnboardButtonPin(buttonNumber, pin))
        return RELEASED;

    return digitalRead(pin) == LOW ? PRESSED : RELEASED;
}

void EvoController::playTone(unsigned int frequency, int duration, bool blocking)
{
    if constexpr (SelectedEvoController::HAS_BUZZER)
    {
        if (duration == 0)
            return;

        tone(SelectedEvoController::BUZZER_PIN, frequency, duration < 0 ? 0 : duration);
        if (blocking && duration > 0)
        {
            delay(duration);
            noTone(SelectedEvoController::BUZZER_PIN);
        }
    }
}

void EvoController::stopTone()
{
    if constexpr (SelectedEvoController::HAS_BUZZER)
    {
        noTone(SelectedEvoController::BUZZER_PIN);
    }
}

void EvoController::setRGB(int r, int g, int b) { showRGB<SelectedEvoController>(r, g, b); }
