#pragma once
#include "DShot600.h"

/**
 * Motors location:
 *   1. Rear Left (CCW)
 *   2. Front Left (CW)
 *   3. Rear Right (CW)
 *   4. Front Right (CCW)
 * Calculates the motor mixing for a custom quadcopter layout.
 *
 * Sign Conventions used:
 * - Throttle: Positive increases overall speed.
 * - Roll:     Positive banks right (Left motors speed up, Right motors slow down).
 * - Pitch:    Positive pitches nose down (Rear motors speed up, Front motors slow down).
 * - Yaw:      Positive yaws right (CCW motors speed up, CW motors slow down).
 */

/**
 * @brief High-level quadcopter Electronic Speed Controller (ESC) manager.
 * 
 * Uses four DShot600 state machines to handle motor mixing, clamping, and throttle
 * distribution across a 4-motor quadcopter frame.
 */
class ESC
{
public:
    /**
     * @brief Pinout and PIO assignment configuration for the 4 quadcopter motors.
     */
    struct MotorsConfig
    {
        uint8_t pin1; ///< GPIO pin for Motor 1 (Rear Left, CCW)
        uint8_t pin2; ///< GPIO pin for Motor 2 (Front Left, CW)
        uint8_t pin3; ///< GPIO pin for Motor 3 (Rear Right, CW)
        uint8_t pin4; ///< GPIO pin for Motor 4 (Front Right, CCW)
        PIO pio;      ///< PIO block instance (pio0 or pio1)
    };

    /**
     * @brief Flight control input parameters passed into motor mixer.
     */
    struct ESCConfig
    {
        uint16_t throttle; ///< Base throttle demand (0 to 1999)
        int16_t roll;      ///< Roll stabilization demand (-999 to 1000)
        int16_t pitch;     ///< Pitch stabilization demand (-999 to 1000)
        int16_t yaw;       ///< Yaw stabilization demand (-999 to 1000)
    };

private:
    DShot600 m_motors[4];

public:
    /**
     * @brief Constructs an ESC controller instance mapped to 4 DShot600 motors.
     * @param config Motor GPIO pin mappings and shared PIO block.
     */
    ESC(const MotorsConfig &config);

    /**
     * @brief Initializes all 4 DShot600 motor instances, starts continuous DMA transmission,
     *        and pauses 2 seconds for ESC arming/boot chimes.
     */
    void init();

    /**
     * @brief Computes quadcopter motor mixing for throttle, pitch, roll, and yaw,
     *        clamps outputs to valid DShot limits, and updates motor speeds.
     * @param config Current throttle and attitude correction inputs.
     */
    void update(const ESCConfig &config);
};
