# Flashing the RP2354B on EvolutionX1E V4.0

## ESP32-S3 motor and encoder panel

After installing the RP factory image, upload the Arduino example
`examples/EvoX1EV2/MotorEncoderPanel/MotorEncoderPanel.ino` to the onboard
ESP32-S3 with native USB CDC enabled. Select the ESP32-S3 USB port. The
RP2040-Zero is only used for SWD. Starting the sketch pulses RP RUN so the RP
boots from flash, including after an SRAM diagnostic.

On the computer, install pyserial and run the following from the library root,
substituting the ESP32-S3 application port:

```console
python firmware/evox1ev2/tools/motor-panel.py --serial COM18
```

Open `http://127.0.0.1:48732/`. Each row shows its signed quadrature count
since RP startup. Counts also update when an encoder is turned by hand.
Forward and Reverse run one output for up to two seconds. Stop all ends the
run early. The ESP32 enforces the time limit even if the browser disconnects.
Release the serial port in Arduino Serial Monitor before starting the panel.

The part on this PCB is **RP2354B**, not RP2345B. The first flash uses SWD. Subsequent flashes can be sent by the ESP32 over the board's existing SPI connection. The RP's USB pins are unconnected, so this PCB cannot use the usual RP USB drag-and-drop method.

## First flash: SWD

Use a Raspberry Pi Debug Probe, or another RP2350-compatible CMSIS-DAP SWD probe. Power the board normally and disconnect motors/servos during initial testing. Stop the ESP32 application from sending SPI commands or toggling GPIO38 while flashing.

Connect H4 as follows, using the schematic's pin numbering rather than assuming header orientation:

| H4 pin | Signal | Probe connection |
|---:|---|---|
| 1 | GND | GND |
| 2 | 3V3 | VTref only, if the probe requires voltage sensing; otherwise leave disconnected |
| 3 | RUN | Leave disconnected for the command below; reset is performed through SWD |
| 4 | SWDIO | SWDIO / DIO |
| 5 | SWCLK | SWCLK / CLK |

Do not connect a probe's power output to H4 pin 2 while the board is powered normally. Raspberry Pi Debug Probe's three-wire SWD connection needs only GND, SWDIO and SWCLK.

The generated `artifacts/evox1ev2/factory-flash.bin` in the parent workspace is the **complete 2 MiB image**: partition table, factory firmware 1.0 in A, blank B. Program it at **0x10000000**. It replaces the entire RP flash contents, so reserve this image for first programming or recovery.

Your computer already has OpenOCD with `target/rp2350.cfg`. From the workspace directory, run this in PowerShell after connecting the probe:

```powershell
$ocdRoot = 'C:/Users/limit/AppData/Local/Arduino15/packages/rp2040/tools/pqt-openocd/4.0.1-8ec9d6f'
$image = (Resolve-Path 'artifacts/evox1ev2/factory-flash.bin').Path.Replace('\', '/')
& "$ocdRoot/bin/openocd.exe" `
  -s "$ocdRoot/share/openocd/scripts" `
  -f interface/cmsis-dap.cfg `
  -f target/rp2350.cfg `
  -c 'adapter speed 1000' `
  -c "program {$image} 0x10000000 verify reset exit"
```

Wait for successful programming and verification. If verification fails, do not continue to SPI updating; check power and SWD wiring. The address above is for the combined factory BIN, **not** either raw ELF.

After flashing, upload `examples/EvoX1EV2/Basic/Basic.ino` to the ESP32 using the board's normal Arduino upload method. It should connect to the RP, recognize factory version `0x00010000`, and read encoder counts. Motor outputs stay stopped.

## Subsequent flashes: SPI, no SWD probe

The easiest route uses an update image embedded in the ESP32 sketch, so no filesystem upload tool is needed.

1. For the supplied first update, open `examples/EvoX1EV2/EmbeddedSpiFirmwareUpdate/EmbeddedSpiFirmwareUpdate.ino`. Its generated `firmware-image.h` already contains the matching version 1.3 image.
2. Upload that sketch to the **ESP32**, using its usual board/port settings. Open Serial Monitor at **115200 baud**. The sketch runs the update once after startup.
3. Keep power connected. The ESP32 streams the image over SPI, the RP verifies and commits the inactive flash slot, then trial-boots the new image.
4. Wait for **`Update installed and confirmed.`** This message means the expected firmware version responded and the ROM accepted it. If the sketch reports a rejected/failed transfer, resolve the error before retrying. If trial confirmation fails, leave power on for the ROM watchdog to revert to the old image, then reconnect and check the version.
5. Upload your normal ESP32 application again. The provided Basic and MotorAndServo sketches accept factory 1.0 and updates 1.1 and 1.3. `EvoDriveBase` needs 1.3. Future application versions should check their expected RP firmware version before confirming a new image.

The updater refuses to reflash the same or an older version. First-flash/SWD is still the recovery path if neither application image can boot.

## Building a later update

From `EVO-arduino/firmware/evox1ev2`, with `PICO_SDK_PATH`, CMake, Ninja and the ARM toolchain configured:

```sh
cmake -S . -B build-update -G Ninja -DEVO_TRY_BEFORE_BUY=ON -DEVO_VERSION_MINOR=4 -DPICO_NO_PICOTOOL=1
cmake --build build-update
node tools/pack-image.mjs build-update/evox1ev2.bin update.bin firmware-image.h 0x00010004
node tools/embed-image.mjs update.bin firmware-image.h ../../examples/EvoX1EV2/EmbeddedSpiFirmwareUpdate/firmware-image.h
```

The example above builds **1.2**. Use a higher minor version for each subsequent release and match the hexadecimal version passed to the packer. Upload the embedded ESP32 updater sketch again. The packer rejects factory/non-trial images; the embedding tool checks size, CRC and embedded version before generating the header.

For large images, the alternative `SpiFirmwareUpdate` example streams the padded image from LittleFS. Copy the padded BIN to `/evox1ev2.bin` and the matching metadata-only header next to that sketch using the filesystem tooling for your ESP32 setup.

The initial image and update image have been compiled and packaged, but physical flashing and rollback have **not been bench-tested**. Verify motor direction/encoder polarity, servo pulses, timeout shutdown and interrupted-update recovery before using a loaded mechanism.

References: [Raspberry Pi SWD/OpenOCD instructions](https://www.raspberrypi.com/documentation/microcontrollers/debug-probe.html), [RP2350 ROM A/B update example](https://github.com/raspberrypi/pico-examples/tree/master/pico_w/wifi/ota_update). Full pin/protocol/build details are in [README.md](README.md).
