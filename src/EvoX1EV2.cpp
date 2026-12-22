#include "EvoX1EV2.h"
#include <Wire.h>
#include <esp_arduino_version.h>
#include <string.h>
#include <esp32-hal-spi.h>
#include <soc/gpio_struct.h>

static const uint8_t servoPins[4]={16,15,9,8};
static EvoX1EV2 *selectedMotorBoard = nullptr;
EvoX1EV2 *EvoX1EV2::motorBoard() { return selectedMotorBoard; }
EvoX1EV2::~EvoX1EV2() {
    if (selectedMotorBoard == this) selectedMotorBoard = nullptr;
    if (_mutex) vSemaphoreDelete(_mutex);
}
bool EvoX1EV2::waitReady(bool state,uint32_t timeout) {
    uint32_t start=millis();
    uint32_t fast=micros();
    while(bool(digitalRead(Ready))!=state) {
        if(millis()-start>=timeout) return false;
        // Replies normally take well under 2 ms. Sleep only for slow flash commands.
        if(micros()-fast<2000) delayMicroseconds(2); else delay(1);
    }
    return true;
}
bool EvoX1EV2::begin(bool resetController) {
    selectedMotorBoard = this;
    if(_begun) return connected();
    if(!_mutex) _mutex=xSemaphoreCreateMutex();
    if(!_mutex) return false;
    pinMode(Cs,OUTPUT);digitalWrite(Cs,HIGH);
    pinMode(Ready,INPUT_PULLDOWN);
    pinMode(ServoEnable,OUTPUT);digitalWrite(ServoEnable,LOW);
    for(auto pin:servoPins) { pinMode(pin,OUTPUT);digitalWrite(pin,LOW); }
    _spi.begin(Sck,Miso,Mosi,Cs);
    Wire.begin(Sda,Scl);Wire1.begin(Sda1,Scl1);
    if (_charger.begin()) _charger.setADC_EN(true);
    if(resetController) { pinMode(Reset,OUTPUT_OPEN_DRAIN);digitalWrite(Reset,LOW);delay(10);digitalWrite(Reset,HIGH);delay(100); }
    _begun=true;
    if(!connected()) { _begun=false;return false; }
    if (!stopAll()) { _begun = false; return false; }
    beginDisplay();
    rgb.begin();
    setRGB(0, 0, 0);
    return true;
}
bool EvoX1EV2::prepareBatteryRead() {
    if (!_begun || _charger.readPartInfoReg() != BQ25887_PARTINFO) return false;
    _charger.wdReset();
    _charger.setADC_EN(true);
    return true;
}

float EvoX1EV2::getBattery() {
    if (!prepareBatteryRead() || _charger.readADCVbatReg() < 0) return NAN;
    return _charger.getADC_VBAT();
}

float EvoX1EV2::getTopBattery() {
    if (!prepareBatteryRead() || _charger.readADCVCellTopReg() < 0) return NAN;
    return _charger.getADC_VCELLTOP();
}

float EvoX1EV2::getBottomBattery() {
    if (!prepareBatteryRead() || _charger.readADCVCellBotReg() < 0) return NAN;
    return _charger.getADC_VCELLBOT();
}

// The RP SPI slave needs chip select high between bytes. Direct registers keep
// that gap near 0.1 us; a frame then takes under 1 ms instead of over 3 ms.
static inline uint8_t transferByte(SPIClass &spi, uint8_t out) {
#if CONFIG_IDF_TARGET_ESP32S3
    constexpr uint32_t cs = 1u << (EvoX1EV2::Cs - 32);
    GPIO.out1_w1tc.val = cs;
    uint8_t in = spiTransferByteNL(spi.bus(), out);
    GPIO.out1_w1ts.val = cs;
    uint32_t start = ESP.getCycleCount();
    while (ESP.getCycleCount() - start < 24) {}
#else
    digitalWrite(EvoX1EV2::Cs, LOW);
    delayMicroseconds(1);
    uint8_t in = spi.transfer(out);
    digitalWrite(EvoX1EV2::Cs, HIGH);
    delayMicroseconds(2);
#endif
    return in;
}
void EvoX1EV2::transferFrame(const uint8_t *tx, uint8_t *rx) {
    _spi.beginTransaction(SPISettings(_spiHz, MSBFIRST, SPI_MODE0));
    for (size_t i = 0; i < EVO_FRAME_SIZE; ++i) {
        rx[i] = transferByte(_spi, tx[i]);
    }
    _spi.endTransaction();
}
bool EvoX1EV2::exchange(uint8_t command,uint32_t arg,const uint8_t *data,uint16_t size,uint8_t *reply) {
    if(!_begun || size>EVO_PAYLOAD_SIZE || (size && !data)) return false;
    if(xSemaphoreTake(_mutex,pdMS_TO_TICKS(2000))!=pdTRUE) return false;
    uint8_t tx[EVO_FRAME_SIZE]={0},rx[EVO_FRAME_SIZE]={0};
    evo_put32(tx,EVO_FRAME_MAGIC);tx[4]=EVO_PROTOCOL_VERSION;tx[5]=command;
    uint16_t sequence=++_sequence;evo_put16(tx+6,sequence);evo_put32(tx+8,arg);evo_put16(tx+12,size);
    if(size) memcpy(tx+16,data,size);evo_put32(tx+284,evo_crc(tx,284));
    bool ok=waitReady(false,1000);
    if(ok) {
        transferFrame(tx,rx);
        ok=waitReady(true,1500);
    }
    if(ok) {
        memset(tx,0,sizeof(tx));
        transferFrame(tx,rx);
        ok=waitReady(false,1000) && evo_frame_valid(rx) && rx[5]==command && evo_get16(rx+6)==sequence;
        if(ok) { _status=(uint8_t)evo_get16(rx+14); if(_status!=EVO_OK) { xSemaphoreGive(_mutex);return false; } if(reply) memcpy(reply,rx+16,EVO_PAYLOAD_SIZE); }
    }
    if(!ok) _status=EVO_BAD_STATE;
    xSemaphoreGive(_mutex);return ok;
}
bool EvoX1EV2::connected() {
    uint8_t reply[EVO_PAYLOAD_SIZE];
    if(!exchange(EVO_INFO,0,nullptr,0,reply)) return false;
    _batchSupported=(reply[8] & EVO_CAP_MOTOR_BATCH)!=0;
    _slowDecaySupported=(reply[8] & EVO_CAP_SLOW_DECAY)!=0;
    _partition=reply[6];
    _version=evo_get32(reply);return reply[4]==6 && reply[5]==4;
}
bool EvoX1EV2::motorPower(uint8_t port,int duty) {
    if(_updating || port<1 || port>6 || duty < -4095 || duty>4095) return false;
    uint8_t payload[4];evo_put32(payload,(uint32_t)(int32_t)duty);
    return exchange(EVO_MOTOR,port,payload,4);
}
bool EvoX1EV2::motorBatch(uint8_t mask, const int32_t (&duties)[6], int32_t (&counts)[6]) {
    if (!_batchSupported || _updating || !mask || (mask & ~EVO_MOTOR_MASK)) return false;
    uint8_t payload[4 * EVO_MOTOR_PORTS], reply[EVO_PAYLOAD_SIZE];
    unsigned size=0;
    for (unsigned i=0; i<EVO_MOTOR_PORTS; ++i) {
        if (!(mask & (1u<<i))) continue;
        int32_t duty=duties[i];
        if (duty!=EVO_DUTY_BRAKE && (duty < -4095 || duty > 4095)) return false;
        evo_put32(payload+size,(uint32_t)duty);
        size+=4;
    }
    if (!exchange(EVO_MOTOR_BATCH,mask,payload,size,reply)) return false;
    for (unsigned i=0; i<EVO_MOTOR_PORTS; ++i)
        counts[i]=(int32_t)evo_get32(reply+4*i);
    return true;
}
bool EvoX1EV2::motorSlowDecay(bool on) { return _slowDecaySupported && !_updating && exchange(EVO_SLOW_DECAY,on,nullptr,0); }
bool EvoX1EV2::motorBrake(uint8_t port) {
    if(_updating || port<1 || port>6) return false;
    uint8_t payload[4];evo_put32(payload,0x80000000u);return exchange(EVO_MOTOR,port,payload,4);
}
bool EvoX1EV2::motorCounts(int32_t (&counts)[6]) {
    uint8_t reply[EVO_PAYLOAD_SIZE];if(!exchange(EVO_COUNTS,0,nullptr,0,reply)) return false;
    for(unsigned i=0;i<6;i++) counts[i]=(int32_t)evo_get32(reply+4*i);return true;
}
bool EvoX1EV2::resetMotorCount(uint8_t port) { return port>=1 && port<=6 && exchange(EVO_ZERO,port,nullptr,0); }
bool EvoX1EV2::stopAll() { _stops=_stops+1; return exchange(EVO_STOP,0,nullptr,0); }
bool EvoX1EV2::servoWriteMicroseconds(uint8_t port,uint16_t us) {
    if(!_begun || _updating || port<1 || port>4 || us<500 || us>2500) return false;
    unsigned i=port-1;
    if(!_servoAttached[i]) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        if(!ledcAttach(servoPins[i],50,14)) return false;
#else
        if(ledcSetup(i,50,14)==0) return false;ledcAttachPin(servoPins[i],i);
#endif
        _servoAttached[i]=true;
    }
    uint32_t duty=(uint32_t(us)*16384u+10000u)/20000u;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    if (!ledcWrite(servoPins[i],duty)) {
        servoDetach(port);
        return false;
    }
#else
    ledcWrite(i,duty);
#endif
    digitalWrite(ServoEnable,HIGH);return true;
}
bool EvoX1EV2::servoWrite(uint8_t port,int degrees) { return degrees>=0 && degrees<=180 && servoWriteMicroseconds(port,500+(degrees*2000)/180); }
void EvoX1EV2::servoDetach(uint8_t port) {
    if(port<1 || port>4) return;unsigned i=port-1;
    if(_servoAttached[i]) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcDetach(servoPins[i]);
#else
        ledcDetachPin(servoPins[i]);
#endif
        _servoAttached[i]=false;pinMode(servoPins[i],OUTPUT);digitalWrite(servoPins[i],LOW);
    }
    bool any=false;for(bool attached:_servoAttached) any|=attached;
    if(!any) digitalWrite(ServoEnable,LOW);
}
bool EvoX1EV2::confirmFirmware() { return exchange(EVO_CONFIRM,0,nullptr,0); }
bool EvoX1EV2::beginFirmwareUpdate(uint32_t size,uint32_t crc) {
    if(_updating || size<4096 || (size%256)!=0 || size>1020u*1024u) return false;
    for(unsigned p=1;p<=4;p++) servoDetach(p);
    uint8_t payload[8];evo_put32(payload,size);evo_put32(payload+4,crc);
    if(!exchange(EVO_UPDATE_BEGIN,0,payload,8)) return false;
    _updating=true;_written=0;_imageSize=size;return true;
}
bool EvoX1EV2::writeFirmwarePage(const uint8_t *data,size_t size) {
    if(!_updating || !data || size!=256 || _written+size>_imageSize) return false;
    if(!exchange(EVO_UPDATE_DATA,_written,data,(uint16_t)size)) return false;
    _written+=size;return true;
}
bool EvoX1EV2::commitFirmwareUpdate() {
    if(!_updating || _written!=_imageSize) return false;
    bool ok=exchange(EVO_UPDATE_COMMIT,0,nullptr,0);if(ok) {_updating=false;delay(200); }return ok;
}
bool EvoX1EV2::abortFirmwareUpdate() { bool ok=exchange(EVO_UPDATE_ABORT,0,nullptr,0);if(ok) _updating=false;return ok; }

void EvoX1EV2::playTone(uint frequency, int duration, bool blocking)
{
    if (duration == 0)
    {
        return;
    }
    else if (duration == -1)
    {
        tone(Buzzer, frequency, 0);
        return;
    }
    else
    {
        tone(Buzzer, frequency, duration);
        if (blocking)
        {
            delay(duration);
            noTone(Buzzer);
        }
    }
}

void EvoX1EV2::stopTone()
{
    noTone(Buzzer);
}

void EvoX1EV2::setRGB(int r, int g, int b)
{
    for (unsigned i = 0; i < PixelCount; ++i)
        rgb.setPixelColor(i, rgb.Color(r, g, b));
    rgb.show();
}
