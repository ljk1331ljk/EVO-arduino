/**
 * @file EvoMotorProfile.h
 * @brief Measured motor constants used by the speed-controlled moves of EvoMotor and EvoMotorPair.
 */

#ifndef EVO_MOTOR_PROFILE_H
#define EVO_MOTOR_PROFILE_H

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

/** EVOMotor200 on the EvolutionX1E V4.0 10 V motor supply. Average of two motors. */
constexpr EvoMotorProfile EVOMotor200Profile = {100.0f, 24.0f, 1.3f};

#endif
