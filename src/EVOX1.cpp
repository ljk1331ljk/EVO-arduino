#include <Evo.h>

void EVOX1::begin()
{
    beginDisplay();

    charger.begin();
    evoPWMDriver.begin();

    rgb.begin();
    setRGB(0, 0, 0);
}

float EVOX1::getBattery()
{
    charger.wdReset();
    charger.setADC_EN(true);
    charger.pollAllRegs();
    return charger.getADC_VBAT();
}

float EVOX1::getTopBattery()
{
    charger.wdReset();
    charger.setADC_EN(true);
    charger.pollAllRegs();
    return charger.getADC_VCELLTOP();
}

float EVOX1::getBottomBattery()
{
    charger.wdReset();
    charger.setADC_EN(true);
    charger.pollAllRegs();
    return charger.getADC_VCELLBOT();
}

void EVOX1::playTone(uint frequency, int duration, bool blocking)
{
    if (duration == 0)
    {
        return;
    }
    else if (duration == -1)
    {
        tone(BUZZER_PIN, frequency, 0);
        return;
    }
    else
    {
        tone(BUZZER_PIN, frequency, duration);
        if (blocking)
        {
            delay(duration);
            noTone(BUZZER_PIN);
        }
    }
}

void EVOX1::stopTone()
{
    noTone(BUZZER_PIN);
}

void EVOX1::waitForButton()
{
    if (pinState != BUTTON_STATE)
    {
        pinMode(BUTTON_PIN, INPUT_PULLUP);
        pinState = BUTTON_STATE;
    }
    while (digitalRead(BUTTON_PIN))
        ;
    while (!digitalRead(BUTTON_PIN))
        ;
}

void EVOX1::waitForPress(int debouncems)
{
    if (pinState != BUTTON_STATE)
    {
        pinMode(BUTTON_PIN, INPUT_PULLUP);
        pinState = BUTTON_STATE;
    }
    while (digitalRead(BUTTON_PIN))
        ;
    delay(debouncems);
}

void EVOX1::waitForRelease(int debouncems)
{
    if (pinState != BUTTON_STATE)
    {
        pinMode(BUTTON_PIN, INPUT_PULLUP);
        pinState = BUTTON_STATE;
    }
    while (!digitalRead(BUTTON_PIN))
        ;
    delay(debouncems);
}

void EVOX1::waitForBump(int debouncems)
{
    if (pinState != BUTTON_STATE)
    {
        pinMode(BUTTON_PIN, INPUT_PULLUP);
        pinState = BUTTON_STATE;
    }
    while (digitalRead(BUTTON_PIN))
        ;
    delay(debouncems);
    while (!digitalRead(BUTTON_PIN))
        ;
    delay(debouncems);
}

ButtonState EVOX1::getButton()
{
    if (pinState != BUTTON_STATE)
    {
        pinMode(BUTTON_PIN, INPUT_PULLUP);
        pinState = BUTTON_STATE;
    }
    return static_cast<ButtonState>(digitalRead(BUTTON_PIN));
}

void EVOX1::setRGB(int r, int g, int b)
{
    this->pinState = RGB_LED_STATE;
    rgb.setPixelColor(0, rgb.Color(r, g, b));
    rgb.show();
}
