#include "EvoBoardDisplay.h"
#include "../controllers/SelectedController.h"

bool EvoBoardDisplay::selectDisplay()
{
    return selectI2CChannel(static_cast<I2CChannel>(SelectedEvoController::DISPLAY_I2C_PORT));
}

void EvoBoardDisplay::beginDisplay()
{
    selectDisplay();
    display.setI2CAddress(SelectedEvoController::SSD1309_ADDR << 1);
    display.begin();
    this->setFontSize(8);
}

void EvoBoardDisplay::flipDisplayOrientation(bool flip)
{
    selectDisplay();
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
    selectDisplay();
    display.clearBuffer();
}

void EvoBoardDisplay::writeToDisplay(int value, int x, int y, bool clear, bool draw)
{
    selectDisplay();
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
    selectDisplay();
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
    selectDisplay();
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
    selectDisplay();
    display.sendBuffer();
}

bool EvoBoardDisplay::selectI2CChannel(I2CChannel channel)
{
    return I2CDevice::getInstance().selectChannel(channel);
}

int EvoBoardDisplay::scanI2CChannel(I2CChannel channel, uint8_t *addresses, int maxAddresses)
{
    int count = 0;
    if (!addresses || !selectI2CChannel(channel))
        return 0;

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

void EvoBoardDisplay::drawPixel(int x, int y, bool clear, bool draw)
{
    selectDisplay();
    if (clear)
        display.clearBuffer();
    display.drawPixel(x, y);
    if (draw)
        display.sendBuffer();
}

void EvoBoardDisplay::drawLine(int x0, int y0, int x1, int y1, bool clear, bool draw)
{
    selectDisplay();
    if (clear)
        display.clearBuffer();
    display.drawLine(x0, y0, x1, y1);
    if (draw)
        display.sendBuffer();
}

void EvoBoardDisplay::drawRect(int x, int y, int width, int height, bool fill, bool clear, bool draw)
{
    selectDisplay();
    if (clear)
        display.clearBuffer();
    fill ? display.drawBox(x, y, width, height) : display.drawFrame(x, y, width, height);
    if (draw)
        display.sendBuffer();
}

void EvoBoardDisplay::drawCircle(int x, int y, int radius, bool fill, bool clear, bool draw)
{
    selectDisplay();
    if (clear)
        display.clearBuffer();
    fill ? display.drawDisc(x, y, radius) : display.drawCircle(x, y, radius);
    if (draw)
        display.sendBuffer();
}

void EvoBoardDisplay::drawTriangle(int x0, int y0, int x1, int y1, int x2, int y2, bool clear, bool draw)
{
    selectDisplay();
    if (clear)
        display.clearBuffer();
    display.drawTriangle(x0, y0, x1, y1, x2, y2);
    if (draw)
        display.sendBuffer();
}
