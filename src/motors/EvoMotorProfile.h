/**
 * @file EvoMotorProfile.h
 * @brief Measured motor constants used by EvoDriveBase.
 */

#ifndef EVO_MOTOR_PROFILE_H
#define EVO_MOTOR_PROFILE_H

#include "EvoMotor.h"

/**
 * @struct EvoMotorProfile
 * @brief How much power one motor type needs, with EvoX1EV2 braking PWM (slow decay).
 *
 * power (0..4095) = offset + perRpm * rpm + perAccel * (rpm per second)
 *
 * Measure once per motor type and supply voltage. One profile serves every
 * motor of that type; the speed controller absorbs the spread between motors.
 */
struct EvoMotorProfile
{
    float offset;   /**< Power that overcomes friction */
    float perRpm;   /**< Extra power per rpm */
    float perAccel; /**< Extra power per rpm/s of acceleration */
};

/** EVOMotor300 on the EvolutionX1E V4.0 10 V motor supply. Average of two motors. */
constexpr EvoMotorProfile EVOMotor300Profile = {220.0f, 15.8f, 1.25f};

/**
 * @brief Finds the built-in profile of a motor type. To add a motor type,
 * define its profile above and add a case here.
 * @return true if the type has been profiled.
 */
inline bool evoMotorProfile(MotorType type, EvoMotorProfile &profile)
{
    switch (type)
    {
    case EVOMotor300:
        profile = EVOMotor300Profile;
        return true;
    default:
        return false;
    }
}

#endif
