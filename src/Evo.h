/**
 * @file Evo.h
 * @brief Everything in the library. The program names its board: EvoX1E, EvoX1P or
 * EvoX1EV2. Select the same board in the Arduino IDE or PlatformIO.
 */

#ifndef EVO_H
#define EVO_H

#define EVO_LIBRARY_VERSION "2.0.0"

#include "controllers/ControllerDefinition.h"
#include "controllers/SelectedController.h"
#include "EvoX1EV2.h"

#include "helper/EvoHC05.h"
#include "helper/EvoI2CDevice.h"
#include "helper/EvoPWMDriver.h"
#include "helper/EvoSensorPort.h"
#include "helper/OTAHandler.h"
#include "helper/Tones.h"

#include "motors/EvoMotor.h"
#include "motors/EvoServo.h"

#include "robotics/EvoMotorPair.h"
#include "robotics/EvoTrace.h"

#include "sensors/EV3ColorSensor.h"
#include "sensors/EV3TouchSensor.h"
#include "sensors/EvoHuskyLens.h"
#include "sensors/EvoIMU.h"
#include "sensors/EvoLineLeader.h"
#include "sensors/EvoOLED.h"
#include "sensors/EvoRGBColorSensor.h"
#include "sensors/EvoTOF.h"
#include "sensors/EvoTriButton.h"

#include "pybricks/EvoHub.h"
#include "pybricks/EvoSensors.h"

using evolib::Acceleration;
using evolib::Axis;
using evolib::Button;
using evolib::Buttons;
using evolib::Color;
using evolib::ColorSensor;
using evolib::DistanceSensor;
using evolib::EvoColorSensor;
using evolib::Hub;
using evolib::IMU;
using evolib::StopWatch;
using evolib::TouchSensor;
using evolib::wait;

#endif
