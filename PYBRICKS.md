# Programming with Pybricks-style functions

`Evo.h` has functions and classes with the names, units and behaviour of [Pybricks](https://docs.pybricks.com), in Arduino C++. The movement functions belong to `EvoMotor` and `EvoMotorPair`, next to their older functions that take motor power.

```cpp
#include <Evo.h>   // select the board EvoX1EV2

Hub hub;
EvoMotor left(M1, EVOMotor300, true), right(M2, EVOMotor300);   // true: turns the other way
EvoMotorPair robot(left, right, 64, 124);   // wheel diameter, wheel spacing in mm

void setup() {
  hub.begin();
  robot.settings(330, {400, 300});       // mm/s, {acceleration, deceleration}
  robot.straight(250);
  robot.turn(90);
  hub.speaker.beep();
}
void loop() {}
```

See `examples/EvoX1EV2`. The movement functions need an EvoX1EV2 with RP2354B firmware 1.3 (run `EmbeddedSpiFirmwareUpdate` once). On the X1E and X1P they return `false`, and `last_error()` says why. The hub and the I2C sensors work on every board.

## Differences in spelling

| Pybricks | Here |
|---|---|
| `Stop.HOLD`, `Color.RED` | `HOLD` or `Stop::HOLD`, `Color::RED` |
| `Port.A`, `Port.B` | `M1`-`M6` motors, `I2C1`-`I2C7` sensors, `S1`-`S4` LEGO sensors (X1E) |
| `run_angle(500, 90, wait=False)` | `run_angle(500, 90, HOLD, false)` |
| An error stops the program | The function returns `false`, `last_error()` says why |

Call `hub.begin()` first in `setup()`. Motors and sensors connect when first used.

## EvoMotor

| Pybricks | Here |
|---|---|
| `Motor(port, positive_direction, gears)` | `EvoMotor(port, type, flip, gear_ratio)`. The type selects the measured profile: `EVOMotor300` or `EVOMotor200`. For others use `set_profile()` |
| `angle()`, `speed()`, `stalled()`, `done()` | Same |
| `reset_angle(angle)` | Same, 0 by default |
| `run(speed)` | `run_speed(speed)`. `run(power)` takes a power from -4095 to 4095 |
| `stop()` | `coast()`. `stop()` brakes, or does what `setStopBehaviour()` says |
| `brake()`, `hold()`, `dc()` | Same |
| `run_time()`, `run_angle()`, `run_target()`, `track_target()` | Same |
| `run_until_stalled(speed, then, duty_limit)` | Same, returns the angle |
| `control.limits(speed, acceleration)` | `limits(speed, acceleration)` |

A blocked move ends with "a wheel stalled" instead of pushing forever. `run_time()` keeps pushing.

## EvoMotorPair

| Pybricks | Here |
|---|---|
| `DriveBase(left, right, wheel_diameter, axle_track)` | `EvoMotorPair(left, right, wheel_diameter, axle_track)`, plus an optional left/right `trim` |
| `straight()`, `turn()`, `drive()` | Same. For `absolute=True` use `turn(angle, HOLD, true, true)` |
| `arc(radius, angle=...)`, `arc(radius, distance=...)` | `arc(radius, angle)`, `arc_distance(radius, distance)` |
| `stop()` | `coast()`. `stop()` brakes, or does what `setStopBehavior()` says |
| `brake()`, `hold()`, `done()`, `stalled()` | Same |
| `distance()`, `angle()`, `state()`, `reset()` | Same |
| `settings(speed, acceleration, turn_rate, turn_acceleration)` | Same. With two values, turns follow at 60 % of the wheel speed |
| `use_gyro(True)` | `use_gyro(imu)` once to set the gyro and turn it on, then `use_gyro(false)` and `use_gyro(true)`. See below |

Speed follows an S-curve. The acceleration is its peak. New moves start from the target that was held, so small errors do not add up. A move given while the robot drives slows down to a stop first, and still ends at the right distance.

### Driving with the gyro

The robot uses its wheel encoders until you set a gyro. After that `straight()`, `turn()`, `arc()`, `drive()`, `angle()` and `hold()` work the same way, but take the heading from the gyro:

```cpp
EvoIMU imu(I2C4);

hub.begin();
if (!robot.use_gyro(imu)) Serial.println(robot.last_error());
robot.straight(250);
robot.turn(90);
robot.use_gyro(false);   // wheel encoders again
```

The heading is absolute. Each move starts from the heading where the last one should have ended, so small errors do not add up: four times `turn(90)` aims at 360, and `straight()` first corrects what the turn before it left. The gyro is not reset between moves. The next move only starts again from the heading that the robot has at that moment:

- after `reset()`, or with `reset_gyro`, the last parameter of `straight()`, `turn()`, `arc()`, `arc_distance()` and `drive()`. It is off by default. When on, `angle()` becomes 0 before the move: `robot.straight(250, Stop::HOLD, true, true);`
- after a move with the gyro turned off. Turning it off and on without a move in between changes nothing.
- after a turn or arc that did not finish, after `drive()` with a turn rate, after a move with motor power, and after `stopAll()`.

If you turn the robot by hand between two moves, the next move turns it back. Call `reset()` after you have put it down in a new place. `imu.reset_heading()` only changes what `imu.heading()` shows.

- Mount the gyro flat with its top up, and keep the robot still when it starts. `imu.ready()` tells when the gyro is calibrated.
- Distances still come from the encoders. Set `axle_track` and `trim` well anyway, because the gyro only corrects what is left.
- While the robot holds, it turns back when you turn it by hand. Use `coast()` before you pick it up.
- A move ends with an error if the gyro stops answering for half a second, or if it disagrees with the wheels by far, for example because it is upside down.
- The gyro is read in the background. The sensors and the screen share the I2C bus with it. Around other I2C code, such as `EvoHuskyLens` or `hub.board.display`, put `I2CGuard guard;` at the start of the block.

## Hub

`Hub` is the board that the build flag selects. `hub.board` has everything else the board can do.

| Pybricks | Here |
|---|---|
| `hub.light.on()`, `off()`, `blink()`, `animate()` | Same. `on(color, number)` sets one light, 1 to 4 on the EvoX1EV2 |
| `hub.speaker.beep()`, `play_notes()` | Same, plus `stop()` |
| `hub.battery.voltage()` | Same, in mV |
| `hub.screen.clear()`, `print()`, `draw_text()`, `draw_pixel()`, `draw_line()`, `draw_box()`, `draw_circle()` (EV3) | Same |
| `Button.CENTER in hub.buttons.pressed()` | `hub.buttons.pressed(Button::CENTER)` or `hub.buttons.pressed().contains(Button::CENTER)`. The buttons are `LEFT`, `CENTER` and `RIGHT`, and only `CENTER` on the X1E. `hub.board.waitForPress()`, `waitForRelease()` and `waitForBump()` wait for one |
| `hub.imu` | `EvoIMU imu(I2C4);` |

## Sensors and tools

| Pybricks | Here |
|---|---|
| `ColorSensor`: `color()`, `hsv()`, `reflection()`, `detectable_colors()` | Same, on `EvoColorSensor`. Set `reflection_range(black, white)` from two `light()` readings. No `ambient()`: the light is always on |
| `UltrasonicSensor`: `distance()` | `EvoTOF`: `distance()` in mm, 2000 when nothing is in range |
| `hub.imu`: `ready()`, `stationary()`, `heading()`, `reset_heading()`, `tilt()`, `angular_velocity()`, `acceleration()` | Same, on `EvoIMU` |
| EV3 `TouchSensor`: `pressed()` | Same (X1E) |
| EV3 `ColorSensor`: `color()`, `reflection()`, `ambient()` | `EV3ColorSensor` (X1E) |
| `wait(ms)`, `StopWatch` | Same |

The names from 2.0.0 still work: `IMU` is `EvoIMU`, `ColorSensor` is `EvoColorSensor` and `DistanceSensor` is `EvoTOF`. `EvoIMU` and `EvoTOF` also keep their older functions, such as `getRelativeHeading()` and `getDistance()`.

`EvoIMU` measures with the compass while a program only uses the older functions, as before. The first use of `use_gyro()` or of a function in the table restarts it without the compass, which motors disturb. Keep the robot still then.

## Not available

`Stop.NONE`, `Stop.COAST_SMART`, `DriveBase.move_by()`, `Car`, `load()`, PID settings, `speaker.volume()`, the charger functions, `multitask()` and the light matrix.

`EvoServo`, `EvoTrace`, `EvoHuskyLens`, `EvoLineSensor` (also called `EvoLineLeader`), `EvoOLED` and `EvoHC05` have no Pybricks equivalent.

## Mixing with the functions that take power

`run()`, `runAngle()`, `move()` and the other older functions still work. One of them takes the motor over from a running move, which then ends with an error. After the first movement function, all motor ports brake between power pulses, so a motor turns faster at the same power than before.
