/**
 * @file EvoPybricks.h
 * @brief The Evo library with the names, units and behaviour of Pybricks.
 *
 * @code
 * #include <EvoPybricks.h>
 * using namespace evo;
 *
 * Hub hub;
 * Motor left(M1, Direction::COUNTERCLOCKWISE), right(M2);
 * DriveBase robot(left, right, 64, 124);
 *
 * void setup() {
 *     hub.begin();
 *     robot.straight(250);
 *     robot.turn(90);
 *     hub.speaker.beep();
 * }
 * void loop() {}
 * @endcode
 *
 * Include Evo.h as well to use the other classes, such as EvoServo. Then do not
 * name a variable imu: a sensor driver in Evo.h uses that name.
 */

#ifndef EVO_PYBRICKS_H
#define EVO_PYBRICKS_H

#include "pybricks/EvoHub.h"
#include "pybricks/EvoParameters.h"
#include "pybricks/EvoRobotics.h"
#include "pybricks/EvoSensors.h"

#endif
