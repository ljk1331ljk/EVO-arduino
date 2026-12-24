#pragma once
#include "EvoI2CDevice.h"
#include "U8g2/U8g2lib.h"

class EvoBoardDisplay {
public:
    U8G2_SSD1306_128X64_NONAME_F_HW_I2C display{U8G2_R0, U8X8_PIN_NONE};
    /**
     * @brief Selects an I2C channel on the multiplexer.
     * @param channel The I2C channel to select.
     * @return false if the multiplexer does not answer.
     */
    bool selectI2CChannel(I2CChannel channel);

    /**
     * @brief Scans for I2C devices on a specific channel.
     * @param channel The I2C channel to scan.
     * @param addresses Pointer to store detected device addresses.
     * @param maxAddresses Maximum number of addresses that can be stored.
     * @return The number of devices found.
     */
    int scanI2CChannel(I2CChannel channel, uint8_t *addresses, int maxAddresses = 5);

    // === Display Functions ===

    /**
     * @brief Flips the orientation of the display
     * @param flip true to flip, false to not flip.
     */
    void flipDisplayOrientation(bool flip = true);

    /**
     * @brief Clears the OLED display.
     */
    void clearDisplay();

    /**
     * @brief Writes an integer to the display at a specific position.
     * @param value The integer value to display.
     * @param x X-coordinate position (0-128).
     * @param y Y-coordinate position (0-64).
     * @param clear Whether to clear the screen before drawing.
     * @param draw Whether to immediately draw the screen.
     */
    void writeToDisplay(int value, int x, int y, bool clear = false, bool draw = false);

    /**
     * @brief Writes a floating-point number to the display at a specific position.
     * @param f The floating-point number to display.
     * @param x X-coordinate position (0-128).
     * @param y Y-coordinate position (0-64).
     * @param clear Whether to clear the screen before drawing.
     * @param draw Whether to immediately draw the screen.
     */
    void writeToDisplay(double f, int x, int y, bool clear = false, bool draw = false);

    /**
     * @brief Writes a string to the display at a specific position.
     * @param c The string to display.
     * @param x X-coordinate position (0-128).
     * @param y Y-coordinate position (0-64).
     * @param clear Whether to clear the screen before drawing.
     * @param draw Whether to immediately draw the screen.
     */
    void writeToDisplay(const char *c, int x, int y, bool clear = false, bool draw = false);

    void writeLineToDisplay(int value, int line, bool clear = false, bool draw = false);

    void writeLineToDisplay(double f, int line, bool clear = false, bool draw = false);

    void writeLineToDisplay(const char *c, int line, bool clear = false, bool draw = false);

    /**
     * @brief Refreshes the display by rendering the current buffer.
     */
    void drawDisplay();

    /**
     * @brief Sets the font size for the display.
     * @param size The font size.
     */
    void setFontSize(uint8_t size);

    void drawPixel(int x, int y, bool clear = false, bool draw = false);
    void drawLine(int x0, int y0, int x1, int y1, bool clear = false, bool draw = false);
    void drawRect(int x, int y, int width, int height, bool fill = false, bool clear = false, bool draw = false);
    void drawCircle(int x, int y, int radius, bool fill = false, bool clear = false, bool draw = false);
    void drawTriangle(int x0, int y0, int x1, int y1, int x2, int y2, bool clear = false, bool draw = false);

    /** @brief Selects the I2C channel of the display. Call it before using display directly. */
    bool selectDisplay();

protected:
    void beginDisplay();
private:
    uint8_t _fontSize = 8;
};
