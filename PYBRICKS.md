# Programming with Pybricks-style functions

`#include <EvoPybricks.h>` gives the library the names, units and behaviour of [Pybricks](https://docs.pybricks.com), in Arduino C++. The older classes (`Evo.h`) still work and can be used in the same program.

```cpp
#include <EvoPybricks.h>
using namespace evo;

Hub hub;
Motor left(M1, Direction::COUNTERCLOCKWISE), right(M2);
DriveBase robot(left, right, 64, 124);   // wheel diameter, axle track in mm

void setup() {
  hub.begin();
  robot.settings(330, {400, 300});       // mm/s, {acceleration, deceleration}
  robot.straight(250);
  robot.turn(90);
  hub.speaker.beep();
}
void loop() {}
```

See `examples/Pybricks`. `Motor` and `DriveBase` need an EvolutionX1E V4.0 with RP2354B firmware 1.3 (run `EmbeddedSpiFirmwareUpdate` once).

## Differences in spelling

| Pybricks | Here |
|---|---|
| `Stop.HOLD`, `Color.RED`, `Direction.CLOCKWISE` | `Stop::HOLD`, `Color::RED`, `Direction::CLOCKWISE` |
| `Port.A`, `Port.B` | `M1`-`M6` motors, `I2C1`-`I2C7` sensors, `S1`-`S4` LEGO sensors (EVOX1) |
| `run_angle(500, 90, wait=False)` | `run_angle(500, 90, Stop::HOLD, false)` |
| An error stops the program | The function returns `false`, `last_error()` says why |

Call `hub.begin()` first in `setup()`. Motors and sensors connect when first used.

## Motor

| Pybricks | Here |
|---|---|
| `Motor(port, positive_direction, gears)` | `Motor(port, direction, gear_ratio, type)`. The type selects the measured profile, `EVOMotor300` by default |
| `angle()`, `speed()`, `stalled()`, `done()` | Same |
| `reset_angle(angle)` | Same, 0 by default |
| `stop()`, `brake()`, `hold()`, `run()`, `dc()` | Same |
| `run_time()`, `run_angle()`, `run_target()`, `track_target()` | Same |
| `run_until_stalled(speed, then, duty_limit)` | Same, returns the angle |
| `control.limits(speed, acceleration)` | `limits(speed, acceleration)` |

A blocked move ends with "a wheel stalled" instead of pushing forever. `run_time()` keeps pushing.

## DriveBase

| Pybricks | Here |
|---|---|
| `DriveBase(left, right, wheel_diameter, axle_track)` | Same, plus an optional left/right `trim` |
| `straight()`, `turn()`, `drive()` | Same. For `absolute=True` use `turn(angle, Stop::HOLD, true, true)` |
| `arc(radius, angle=...)`, `arc(radius, distance=...)` | `arc(radius, angle)`, `arc_distance(radius, distance)` |
| `stop()`, `brake()`, `hold()`, `done()`, `stalled()` | Same |
| `distance()`, `angle()`, `state()`, `reset()` | Same |
| `settings(speed, acceleration, turn_rate, turn_acceleration)` | Same. With two values, turns follow at 60 % of the wheel speed |
| `use_gyro()` | Left out: the robot drives on its wheel encoders only |

Speed follows an S-curve. The acceleration is its peak. New moves start from the target that was held, so small errors do not add up. A move given while the robot drives slows down to a stop first, and still ends at the right distance.

## Hub

`Hub` is the EvolutionX1E V4.0 and `HubX1` the EVOX1.

| Pybricks | Here |
|---|---|
| `hub.light.on()`, `off()`, `blink()`, `animate()` | Same |
| `hub.speaker.beep()`, `play_notes()` | Same, plus `stop()` |
| `hub.battery.voltage()` | Same, in mV |
| `hub.screen.clear()`, `print()`, `draw_text()`, `draw_pixel()`, `draw_line()`, `draw_box()`, `draw_circle()` (EV3) | Same |
| `hub.buttons.pressed()` | `hub.button.pressed()` on `HubX1` |
| `hub.imu` | `IMU imu(I2C4);` |

## Sensors and tools

| Pybricks | Here |
|---|---|
| `ColorSensor`: `color()`, `hsv()`, `reflection()`, `detectable_colors()` | Same. Set `reflection_range(black, white)` from two `light()` readings. No `ambient()`: the light is always on |
| `UltrasonicSensor`: `distance()` | `DistanceSensor`: `distance()` in mm, 2000 when nothing is in range |
| `hub.imu`: `ready()`, `stationary()`, `heading()`, `reset_heading()`, `tilt()`, `angular_velocity()`, `acceleration()` | Same, on the `IMU` class |
| EV3 `TouchSensor`: `pressed()` | Same (EVOX1) |
| EV3 `ColorSensor`: `color()`, `reflection()`, `ambient()` | `EV3ColorSensor` (EVOX1) |
| `wait(ms)`, `StopWatch` | Same |

## Not available

`Stop.NONE`, `Stop.COAST_SMART`, `DriveBase.move_by()`, `Car`, `load()`, PID settings, `speaker.volume()`, the charger functions, `multitask()` and the light matrix.

`EvoServo`, `EvoTrace`, `EvoHuskyLens`, `EvoLineLeader`, `EvoOLED` and `EvoHC05` have no Pybricks equivalent. Include `Evo.h` as well to use them, and then do not name a variable `imu`, because a sensor driver uses that name.

## Using it with older EvoMotor code

Once a `Motor`, `DriveBase` or `EvoDriveBase` has started, all motor ports brake between power pulses. `EvoMotor` then turns faster at the same power. An `EvoMotor` command to a port that is in use takes that motor over and ends the running move.
