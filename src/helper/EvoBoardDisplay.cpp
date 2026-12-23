#include "EvoBoardDisplay.h"
#include "X1pins.h"

void EvoBoardDisplay::beginDisplay()
{
    I2CDevice::getInstance().selectChannel(SSD1309_CHANNEL);
    display.begin();
    this->setFontSize(8);
}

void EvoBoardDisplay::flipDisplayOrientation(bool flip)
{
    selectI2CChannel(SSD1309_CHANNEL);
    display.setFlipMode(flip);
}

void EvoBoardDisplay::setFontSize(uint8_t size)
{
    _fontSize = size;
    display.setFontPosTop();
    switch (size)
    {
    case 4:
        display.setFont(u8g2_font_minimal3x3_tu);
        break;
    case 5:
        display.setFont(u8g2_font_u8glib_4_tf);
        break;
    case 6:
        display.setFont(u8g2_font_tiny5_tf);
        break;
    case 7:
        display.setFont(u8g2_font_5x7_tf);
        break;
    case 8:
        display.setFont(u8g2_font_6x10_tf);
        break;
    case 9:
        display.setFont(u8g2_font_profont12_tf);
        break;
    case 10:
        display.setFont(u8g2_font_6x13_tf);
        break;
    default:
        display.setFont(u8g2_font_5x7_tf);
    }
}

void EvoBoardDisplay::clearDisplay()
{
    I2CDevice::getInstance().selectChannel(SSD1309_CHANNEL);
    display.clearBuffer();
}

void EvoBoardDisplay::writeToDisplay(int value, int x, int y, bool clear, bool draw)
{
    I2CDevice::getInstance().selectChannel(SSD1309_CHANNEL);
    if (clear)
    {
        this->clearDisplay();
    }
    char myString[16];
    itoa(value, myString, 10);
    display.drawStr(x, y, myString);
    if (draw)
    {
        this->drawDisplay();
    }
}

void EvoBoardDisplay::writeToDisplay(double f, int x, int y, bool clear, bool draw)
{
    I2CDevice::getInstance().selectChannel(SSD1309_CHANNEL);
    if (clear)
    {
        this->clearDisplay();
    }
    char myString[16];
    dtostrf(f, 1, 2, myString);
    display.drawStr(x, y, myString);
    if (draw)
    {
        this->drawDisplay();
    }
}

void EvoBoardDisplay::writeToDisplay(const char *c, int x, int y, bool clear, bool draw)
{
    I2CDevice::getInstance().selectChannel(SSD1309_CHANNEL);
    if (clear)
    {
        this->clearDisplay();
    }
    display.drawStr(x, y, c);
    if (draw)
    {
        this->drawDisplay();
    }
}

void EvoBoardDisplay::writeLineToDisplay(int value, int line, bool clear, bool draw)
{
    writeToDisplay(value, 0, line * _fontSize, clear, draw);
}

void EvoBoardDisplay::writeLineToDisplay(double f, int line, bool clear, bool draw)
{
    writeToDisplay(f, 0, line * _fontSize, clear, draw);
}

void EvoBoardDisplay::writeLineToDisplay(const char *c, int line, bool clear, bool draw)
{
    writeToDisplay(c, 0, line * _fontSize, clear, draw);
}

void EvoBoardDisplay::drawDisplay()
{
    I2CDevice::getInstance().selectChannel(SSD1309_CHANNEL);
    display.sendBuffer();
}

void EvoBoardDisplay::selectI2CChannel(I2CChannel channel)
{
    I2CDevice::getInstance().selectChannel(channel);
}

int EvoBoardDisplay::scanI2CChannel(I2CChannel channel, uint8_t *addresses, int maxAddresses)
{
    int count = 0;
    selectI2CChannel(channel);

    for (uint8_t address = 1; address < 127; ++address)
    {
        if ((count < maxAddresses) &&
            I2CDevice::getInstance().isI2CConnected(address))
        {
            addresses[count] = address;
            count++;
        }
    }
    return count;
}
