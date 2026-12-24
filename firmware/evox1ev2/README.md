# EvoX1EV2

For step-by-step initial and subsequent programming, see [FLASHING.md](FLASHING.md).

This firmware is for U2 **RP2354B**, the 80-pin variant with 2 MiB of stacked flash. It is not RP2040 firmware. Initial programming uses the H4 SWD header; USB D+/D− are unconnected on this PCB. Later updates use the ESP32 SPI link.

The pin mapping was read through EasyEDA Run API Gateway on 2026-12-13 from project `EvolutionV2-X1 V2` (`c1e85acd2b3446b495e4608003b400d2`), board `EvolutionX1E V4.0`, PCB `0c4b18780041431b9d8fa032c619fcfe`. Both PCB and schematic netlists agree for the controller, motor and servo connections. [board-netlist-extract.json](board-netlist-extract.json) preserves the verified pins of 15 relevant components. Full exported evidence is in the parent workspace's `easyeda-bridge/evolution-netlist.json` and `evolution-pcb.json`.

## Wiring

| Function | ESP32 GPIO | RP2354B GPIO / connection |
|---|---:|---|
| MOSI | 39 | 0 / SPI0 RX |
| CS, active low | 40 | 1 / SPI0 CSn |
| SCK | 41 | 2 / SPI0 SCK |
| MISO | 42 | 3 / SPI0 TX |
| Response ready | 48 | 29, low for request phase, high for response phase |
| Controller reset | 38 | RUN, open drain |
| Driver wake | — | 28 / NSLEEP |
| Servo 1..4 | 16, 15, 9, 8 | Direct ESP32 LEDC through U4 TXS0104E |
| Servo output enable | 21 | U4 OE, active high |
| Buzzer | 14 | R1 drives the base of U6 |
| NeoPixel data | 3 | DIN of LED0, followed by LED1–LED3 (WS2812B-V6, GRB) |
| OLED header H3 | 1, 2 | U11 at 0x70, channel 7 (library port I2C8), shared with connector I2C8 |
| I2C / auxiliary I2C | 1, 2 / 12, 13 | ESP32 |

| Motor port | Positive / negative input GPIO | Encoder A / B GPIO |
|---|---|---|
| M1 | 4 / 5 | 10 / 11 |
| M2 | 6 / 7 | 8 / 9 |
| M3 | 12 / 13 | 18 / 19 |
| M4 | 14 / 15 | 16 / 17 |
| M5 | 24 / 25 | 20 / 21 |
| M6 | 26 / 27 | 22 / 23 |

Even-numbered motors have reversed DRV8833 output labels; the table above follows each connector's pin 1 versus pin 6. Encoder counts use full quadrature; validate encoder sign with the actual motor. Illegal two-bit transitions are ignored. PWM is approximately 24.4 kHz at the default 150 MHz clock. `motorPower()` accepts raw signed duty −4095..4095, `motorBrake()` drives both bridge inputs high, and zero duty coasts. A 500 ms absence of successful SPI commands forces NSLEEP low. Accepted firmware also enables a one-second hardware watchdog; tentative firmware keeps the ROM trial watchdog unmodified. No closed-loop control runs on the RP chip; existing `EvoMotor` motion control remains on the ESP32 with remote encoder reads.

## Arduino API

```cpp
#include <Evo.h>
EvoX1EV2 evo;
EvoMotor motor(M5, EV3LargeMotor);
EvoServo servo(evo, SERVO1, SG90);

void setup() {
    if (!evo.begin()) return;
    if (evo.firmwareVersion() != 0x00010000 && evo.firmwareVersion() != 0x00010001 && evo.firmwareVersion() != 0x00010003) return;
    if (!evo.confirmFirmware()) return;
    motor.begin();
    servo.begin();
    servo.write(90);
}
void loop() { evo.heartbeat(); delay(50); }
```

Call `evo.begin()` before `motor.begin()` to select the RP2354 for motors M1 through M6. Pass the board to `EvoServo` for SERVO1 through SERVO4. `setPulse()` uses microseconds for new-board servos; `setPWM()` uses 4096 ticks of a 20 ms frame and accepts no wrap-around pulse. Servo pulse limits are 500..2500 us. Arduino core 2.x reserves LEDC channels 0..3; core 3.x allocates channels by pin. Do not share these channels or pins with other PWM outputs. Keep the board and motor objects alive for the lifetime of their FreeRTOS tasks.

The board-aware motor worker refreshes the RP's 500 ms command timeout while
an encoderless motor runs. Applications using raw `evo.motorPower()` must
refresh the timeout themselves. `motor.setCount()` and `resetCount()` change
the origin for that motor object after a successful encoder read.

| Arduino servo channel | ESP32-S3 signal | Signal / 5 V / GND header pins |
|---|---|---|
| SERVO1 | GPIO16 | H1: 5 / 3 / 1 |
| SERVO2 | GPIO15 | H1: 6 / 4 / 2 |
| SERVO3 | GPIO9 | H2: 5 / 3 / 1 |
| SERVO4 | GPIO8 | H2: 6 / 4 / 2 |

Call `servo.writeMicroseconds(1500)` for a nominal neutral pulse, or
`servo.write(position)` to use the configured position range. The first
write starts 50 Hz PWM and enables U4 through GPIO21. `servo.detach()`
stops that channel; detaching the final active channel disables U4.
The servo headers require the board's 5 V rail. Choose pulse endpoints for
the attached servo using `setPulse(minUs, maxUs)`.

The Arduino IDE example **EVO → EvoX1EV2 → MotorAndServo** exercises these
library calls from Serial Monitor at 115200 baud. Send `f` or `r` for a
one-second M1 run, `c` to read its encoder, `n` for SERVO1 neutral,
`a` for 45 degrees, or `d` to detach. Outputs start idle.

`EvoX1EV2::begin()` starts both I2C buses and disables servo outputs, but does not initialize the legacy `EVOX1` singleton or PCA9685. Other peripherals can be initialized separately. The legacy LEGO paired sensor-port pin assignments do not describe the new single-signal CN1..CN4 connectors (GPIO5,7,4,6). No changes to their old enum mapping are made.

## Build

Requires Pico SDK 2.3.1, CMake, Ninja (or another CMake generator) and an Arm compiler supporting Cortex-M33. Validated SDK commit: `079c6f39023649b154152db30f1d781e884879bc`. Firmware does not use USB, Wi-Fi or core 1. Set `PICO_SDK_PATH` to your SDK checkout. Use the same SDK version for reproducibility.

```sh
cmake -S . -B build-factory -G Ninja -DEVO_TRY_BEFORE_BUY=OFF -DEVO_VERSION_MINOR=0 -DPICO_NO_PICOTOOL=1
cmake --build build-factory
cmake -S . -B build-update -G Ninja -DEVO_TRY_BEFORE_BUY=ON -DEVO_VERSION_MINOR=3 -DPICO_NO_PICOTOOL=1
cmake --build build-update
picotool partition create partitions.json partitions.bin -t bin
```

The factory image must have TBYB **off** so it can boot normally after first programming. Update images must have TBYB **on**. Version metadata is embedded in the ROM image definition. Factory is 1.0; the current update is 1.3. Increment `EVO_VERSION_MINOR` for each later update so normal boot selection is unambiguous.

## Straight S-curve moves (firmware 1.3)

`EvoMotorPair` drives a two-wheel robot in mm and degrees on its encoders, at 100 Hz. Program `examples/EvoX1EV2/EmbeddedSpiFirmwareUpdate` once first; `begin()` reports an error on older firmware.

```cpp
EvoX1EV2 evo;
EvoMotor left(M1, EVOMotor300, true), right(M2, EVOMotor300);
EvoMotorPair robot(left, right, 64, 124, 0.0195); // wheel diameter mm, wheel spacing mm, trim
// after evo.begin():
robot.settings(330, {400, 300});   // top speed mm/s, {acceleration, deceleration} mm/s^2
robot.straight(250);
robot.turn(90);
```

| Set | When | Values |
|---|---|---|
| Motor profile | Once per motor type and supply voltage | `offset`, `perRpm`, `perAccel` in `src/motors/EvoMotorProfile.h` |
| Robot | Once per robot | Wheel diameter, wheel spacing, trim |
| Motion: `settings()` | Per robot, or before a move | Top speed, acceleration, deceleration |

- The top speed is lowered when the distance is too short to reach it.
- Trim is the left wheel's travel per turn over the right's, minus 1. Raise it if the robot drifts right going forward.
- Encoders cannot see wheel slip, so the real heading also depends on the floor and wheels.
- The gains were tuned on one robot (64 mm wheels, 124 mm spacing).

To profile a new motor type, raise the wheels, enable `motorSlowDecay(true)` and hold several constant powers in both directions. Fit `power = offset + perRpm * rpm` to the steady speeds, then find `perAccel` from speed steps. Average the motors, then add the profile in `EvoMotorProfile.h` and a case in `EvoMotion.h`, or pass it to `set_profile()`.

Firmware 1.3 also adds `motorBatch()`, which sets several motors and reads all counts in one message, and `motorSlowDecay()`, which brakes instead of coasting between PWM pulses.

## First programming over SWD

H4: pin 1 GND, 2 3V3 reference, 3 RUN, 4 SWDIO, 5 SWCLK. Use an RP2350-compatible SWD probe and OpenOCD. The **physical flash** layout is:

| Offset | Length | Contents |
|---|---:|---|
| 0 | 4 KiB | Partition table |
| 0x1000 | 1020 KiB | Slot A |
| 0x100000 | 1020 KiB | Slot B |
| 0x1FF000 | 4 KiB | Reserved |

Program `partitions.bin` at physical/XIP address `0x10000000`, and the **factory** `evox1ev2.bin` at `0x10001000`, with B blank. Reset the chip normally. The ROM handles translation from the storage partition to the program's link address. Do not flash the raw ELF to address zero over the partition table. To make a full 2 MiB factory image with B blank: `node tools/factory-image.mjs partitions.bin build-factory/evox1ev2.bin factory-flash.bin`. Program that file at `0x10000000`. Verify programmed bytes using the probe before reset.

No hardware has been programmed by this change.

## Subsequent updates over SPI

1. Build a TBYB update image and pad it to a flash page. CRC covers the padded bytes:

   `node tools/pack-image.mjs build-update/evox1ev2.bin evox1ev2.bin firmware-image.h 0x00010003`

2. Put the padded BIN into the ESP32's LittleFS as `/evox1ev2.bin`, and put the generated header next to `examples/EvoX1EV2/SpiFirmwareUpdate/SpiFirmwareUpdate.ino`. Use the reported version that matches the build. The example streams 256-byte pages from LittleFS; it does not load the entire firmware into RAM.
3. `beginFirmwareUpdate(size, crc)` disables motors and detaches servos. It refuses updates before the current image is confirmed, or when the ROM does not identify the exact inactive A/B partition. It erases only the inactive slot.
4. `writeFirmwarePage()` sends sequential 256-byte pages. Pages are read back after programming. The first 4 KiB sector remains in RAM until commit, so an interrupted transfer has no bootable image header. Out-of-order pages, bad frame CRC, length mismatches, images smaller than 4 KiB and oversized images are rejected. On a transport error, abort and restart the update; do not advance to the next page.
5. `commitFirmwareUpdate()` verifies the whole transfer CRC and requires the expected ARM Secure RP2350 trial-boot image definition. It writes the first sector with the image-definition page last, verifies it, and requests a ROM flash-update boot. The old active slot is preserved during transfer. A failed/incomplete transfer is not committed. This parser expects the SDK 2.3.1 image block used by this build; changing its metadata layout requires updating the parser.
6. The ESP32 must reconnect, verify the expected version/protocol and call `confirmFirmware()` within the ROM's trial window (approximately 16.7 seconds). Until then the new image is tentative. A failed trial reverts to the previous accepted image. `confirmFirmware()` stops motors before buying the image. The example provides a place for application-specific self-checks.

CRC detects accidental corruption; it does not authenticate images. These builds do not provision secure boot or OTP keys. `PICO_NO_PICOTOOL=1` builds raw BIN/ELF without signing/hashing postprocessing.

## Protocol and recovery

SPI0 slave, mode 0, 8-bit, MSB first. The library runs it at 10 MHz with about 0.1 us of CS high between bytes. An RP2 SPI slave needs clk_peri / 12 or less, here 12.5 MHz. 26.67 MHz passed the Arduino bench test but corrupted requests from MicroPython, and 40 MHz corrupts every reply. `setSpiFrequency()` changes it. Each request and response is 288 bytes with CS pulsed low for each byte. Integers are little endian; CRC32 is IEEE over bytes 0..283. Header layout and command/status constants are shared in `src/helper/EvoX1EV2Protocol.h`. The host serializes SPI operations with a FreeRTOS mutex.

The host sends a request when READY is low, then waits for READY high before clocking the response, then waits for READY low. The response echoes command/sequence. The controller times out partial transfers and response reads after two seconds. For transport loss in the middle of a phase, stop host traffic for more than two seconds or reset RUN before reconnecting. API calls are intended for task context, not ISR context. Own one board instance; do not run updates concurrently with motor-control tasks.

The frame payload is not an existing EVO firmware protocol: ESP32 library and RP firmware must be deployed together.

## Validation and remaining bench checks

Compile both factory and update builds with warnings treated as errors, compile the Arduino examples for ESP32-S3, and run `node --test tools/pack-image.test.mjs`. Then bench-test with the mechanism unloaded: each motor direction and encoder polarity, all four servo pulse widths and OE, motor shutdown after host traffic stops, both A→B and B→A updates, trial rejection, bad image CRC, reset during erase/program/commit, and reset recovery. Hardware behavior and power-loss recovery have not yet been tested on a physical board.

Reference: Raspberry Pi's [RP2350 OTA example](https://github.com/raspberrypi/pico-examples/tree/master/pico_w/wifi/ota_update) documents ROM A/B updates and try-before-you-buy behavior.
