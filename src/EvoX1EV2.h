#ifndef EVO_X1EV2_H
#define EVO_X1EV2_H
#include <Arduino.h>
#include <SPI.h>
#include "controllers/BoardChoice.h"
#include "controllers/EvoController.h"
#include "helper/Tones.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "helper/EvoX1EV2Protocol.h"

/** EvoX1EV2, RP2354B coprocessor.
 * Pins are ESP32 GPIO numbers unless named Rp*. Motors use raw duty, not deg/s.
 * Call begin() once before using outputs. One instance owns the SPI bus. */
class EvoX1EV2 : public EvoController {
    friend class EvoMotor;
    friend class EvoMotionEngine;
public:
    static constexpr int Sck=41, Mosi=39, Miso=42, Cs=40, Reset=38, Ready=48;
    static constexpr int ServoEnable=21, Buzzer=14, Pixels=3, PixelCount=4;
    static constexpr int Sda=1, Scl=2, Sda1=12, Scl1=13;
    // What the shared code asks of every board.
    static constexpr EvoControllerId ID = 3;
    static constexpr const char *NAME = "EvoX1EV2";
    static constexpr bool HAS_RGB_LED = true, HAS_DISPLAY = true, HAS_BUZZER = true, HAS_BATTERY_CHARGER = true;
    static constexpr bool HAS_I2C_MULTIPLEXER = true, HAS_MOTOR_CONTROLLER = true;
    static constexpr bool HAS_EV3_SENSOR_PORTS = false, HAS_HC05 = false, HAS_PWM_MULTIPLEXER = false;
    static constexpr bool HAS_BOOT_LED = false, HAS_SHUTDOWN_PIN = false, HAS_NSLEEP_PIN = false;
    static constexpr uint8_t MOTOR_COUNT = 6, SERVO_COUNT = 4, GPIO_COUNT = 4, BUTTON_COUNT = 3, I2C_CHANNEL_COUNT = 8;
    static constexpr uint8_t GPIO1 = 5, GPIO2 = 7, GPIO3 = 4, GPIO4 = 6; // connectors CN1 to CN4
    // Left, center and right with the text on the board upright: SW1, SW10 and SW2.
    // Left is GPIO47: another connected board pulls GPIO46 down. V4.0 boards have SW1 on GPIO46 and need a wire to GPIO47.
    static constexpr uint8_t buttonPin(uint8_t index) { return index == 0 ? 47 : (index == 1 ? 11 : 10); }
    static constexpr MotorPinDefinition motorPins(uint8_t) { return MotorPinDefinition{0, 0, 0, 0}; } // on the RP2354B
    static constexpr uint8_t BUZZER_PIN = Buzzer, PIXEL_PIN = Pixels, PIXEL_COUNT = PixelCount;
    static constexpr uint16_t PIXEL_TYPE = 0x52; // NEO_GRB + NEO_KHZ800
    static constexpr uint8_t SDA0_PIN = Sda, SCL0_PIN = Scl, SDA1_PIN = Sda1, SCL1_PIN = Scl1;
    static constexpr uint8_t I2C1 = 0, I2C2 = 1, I2C3 = 2, I2C4 = 3, I2C5 = 4, I2C6 = 5, I2C7 = 6, I2C8 = 7;
    static constexpr uint8_t DISPLAY_I2C_PORT = 7;
    static constexpr uint8_t TCA9548A_ADDR = 0x70, SSD1309_ADDR = 0x3C, BATTERY_CHARGER_ADDRESS = 0x6A, PCA9685PW_ADDRESS = 0x40;

    template <int chosen = EVO_CHOSEN_BOARD>
    explicit EvoX1EV2(SPIClass &spi = SPI) : _spi(spi)
    {
        static_assert(chosen == ID, "This program uses EvoX1EV2, but another board is selected. "
                                    "Arduino IDE: choose EvoX1EV2 in Tools > Board. PlatformIO: use its board file or -DEVO_BOARD_X1EV2.");
        evoLibraryBuiltForThisBoard();
    }
    ~EvoX1EV2();
    EvoX1EV2(const EvoX1EV2&)=delete;
    EvoX1EV2& operator=(const EvoX1EV2&)=delete;
    static EvoX1EV2 *motorBoard();
    bool begin(bool resetController=true);
    bool connected();
    /** Battery ADC readings in volts. Return NAN if the charger is unavailable. */
    float getBattery();
    float getTopBattery();
    float getBottomBattery();
    /** Motor ports 1..6; duty -4095..4095; zero coasts. */
    bool motorPower(uint8_t port,int duty);
    // Bit 0 selects M1. Only selected duty entries are applied. All six
    // signed counts are returned in port order from one encoder snapshot.
    bool motorBatch(uint8_t mask, const int32_t (&duties)[6], int32_t (&counts)[6]);
    bool supportsMotorBatch() const { return _batchSupported; }
    // Brake instead of coast between PWM pulses: more linear at low speed. Off
    // after begin(). Needs RP firmware 1.3; false if unsupported. Duty/speed
    // curves differ between the two modes, so recalibrate after changing it.
    bool motorSlowDecay(bool on);
    bool supportsSlowDecay() const { return _slowDecaySupported; }
    uint8_t firmwarePartition() const { return _partition; }
    bool motorBrake(uint8_t port);
    bool motorCounts(int32_t (&counts)[6]);
    bool resetMotorCount(uint8_t port);
    bool stopAll();
    /** Servo ports 1..4: GPIO16,15,9,8 via TXS0104E. 50 Hz, 500..2700 us. */
    bool servoWriteMicroseconds(uint8_t port,uint16_t us);
    bool servoWrite(uint8_t port,int degrees);
    void servoDetach(uint8_t port);
    /** Call periodically (<250 ms) while running motors to maintain the 500 ms lease. */
    bool heartbeat() { return connected(); }
    uint32_t firmwareVersion() const { return _version; }
    /** SPI clock to the RP2354B in Hz, 10 MHz by default. As an SPI slave, the RP2354B
     * needs 12.5 MHz (its 150 MHz clock / 12) or less. Faster clocks have worked in one
     * program and corrupted frames in another. Every frame is protected by a CRC. */
    void setSpiFrequency(uint32_t hz) { _spiHz = hz; }
    uint8_t lastStatus() const { return _status; }
    /** Accept a TBYB image only after checking version/protocol and outputs. */
    bool confirmFirmware();
    /** Updates use the generated .bin (not UF2). CRC32 is IEEE, unpadded bytes. */
    bool beginFirmwareUpdate(uint32_t size,uint32_t crc);
    bool writeFirmwarePage(const uint8_t *data,size_t size);
    bool commitFirmwareUpdate();
    bool abortFirmwareUpdate();
private:
    bool prepareBatteryRead();
    void transferFrame(const uint8_t *tx, uint8_t *rx);
    bool exchange(uint8_t command,uint32_t arg,const uint8_t *data,uint16_t size,uint8_t *reply=nullptr);
    bool waitReady(bool state,uint32_t timeout);
    SPIClass &_spi;
    uint32_t _spiHz=10000000;
    SemaphoreHandle_t _mutex=nullptr;
    bool _batchSupported=false,_slowDecaySupported=false;
    uint8_t _partition=255;
    bool _begun=false,_updating=false;
    volatile uint32_t _stops=0; // stopAll() calls, seen by the motion controller
    uint16_t _sequence=0;
    uint32_t _version=0,_written=0,_imageSize=0;
    uint8_t _status=EVO_BAD_STATE;
    bool _servoAttached[4]={false,false,false,false};
};
#endif
