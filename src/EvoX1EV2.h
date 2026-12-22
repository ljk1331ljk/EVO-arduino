#ifndef EVO_X1EV2_H
#define EVO_X1EV2_H
#include <Arduino.h>
#include <SPI.h>
#include "helper/EvoBoardDisplay.h"
#include "helper/EvoBQ25887.h"
#include "helper/AdafruitSensors/Adafruit_NeoPixel.h"
#include "helper/Tones.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "helper/EvoX1EV2Protocol.h"

/** EvolutionV2-X1 V2 / EvolutionX1E V4.0, RP2354B coprocessor.
 * Pins are ESP32 GPIO numbers unless named Rp*. Motors use raw duty, not deg/s.
 * Call begin() once before using outputs. One instance owns the SPI bus. */
class EvoX1EV2 : public EvoBoardDisplay {
    friend class EvoMotor;
    friend class EvoMotionEngine;
public:
    static constexpr int Sck=41, Mosi=39, Miso=42, Cs=40, Reset=38, Ready=48;
    static constexpr int ServoEnable=21, Buzzer=14, Pixels=3, PixelCount=4;
    static constexpr int Sda=1, Scl=2, Sda1=12, Scl1=13;
    explicit EvoX1EV2(SPIClass &spi=SPI): _spi(spi) {}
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
    void playTone(uint frequency, int duration = -1, bool blocking = true);
    void stopTone();
    void setRGB(int r, int g, int b);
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
    /** Servo ports 1..4: GPIO16,15,9,8 via TXS0104E. 50 Hz, 500..2500 us. */
    bool servoWriteMicroseconds(uint8_t port,uint16_t us);
    bool servoWrite(uint8_t port,int degrees);
    void servoDetach(uint8_t port);
    /** Call periodically (<250 ms) while running motors to maintain the 500 ms lease. */
    bool heartbeat() { return connected(); }
    uint32_t firmwareVersion() const { return _version; }
    /** SPI clock to the RP2354B in Hz, 26.67 MHz by default. 40 MHz corrupts replies.
     * Lower it if exchanges fail. Every frame is protected by a CRC. */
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
    EvoBQ25887 _charger;
    bool prepareBatteryRead();
    void transferFrame(const uint8_t *tx, uint8_t *rx);
    bool exchange(uint8_t command,uint32_t arg,const uint8_t *data,uint16_t size,uint8_t *reply=nullptr);
    bool waitReady(bool state,uint32_t timeout);
    Adafruit_NeoPixel rgb{PixelCount, Pixels, NEO_GRB + NEO_KHZ800};
    SPIClass &_spi;
    uint32_t _spiHz=26666666;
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
