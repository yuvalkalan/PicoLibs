#pragma once
#include <stdint.h>
#include "BMI270.h"
#include "ESC.h"

/**
 * @brief Tuning gains and saturation limits for a single PID control axis.
 */
struct PIDGains
{
    float kp;      ///< Proportional gain coefficient
    float ki;      ///< Integral gain coefficient
    float kd;      ///< Derivative gain coefficient
    float max_i;   ///< Maximum integral term magnitude (anti-windup limit)
    float out_min; ///< Minimum PID output clamp (e.g. -1000)
    float out_max; ///< Maximum PID output clamp (e.g. +999)
};

/**
 * @brief Discrete PID controller for a single flight axis (roll, pitch, or yaw).
 * 
 * Supports anti-windup clamping, filtered derivative on measurement, and direct
 * gyro angular rate injection for D-term in angle stabilization modes.
 */
class PIDAxis
{
public:
    /**
     * @brief Constructs a single-axis PID controller.
     * @param gains PID tuning coefficients and saturation limits.
     */
    PIDAxis(const PIDGains &gains);

    /**
     * @brief Updates PID tuning gains and anti-windup limits.
     * @param gains New tuning parameters.
     */
    void setGains(const PIDGains &gains);

    /**
     * @brief Resets accumulator, integrator state, and filter history to zero.
     */
    void reset();

    /**
     * @brief Computes PID output using Setpoint and Measurement.
     * @param setpoint Desired value (e.g. target angle in deg or target rate in DPS)
     * @param measurement Current value from IMU
     * @param dt Time step in seconds
     * @param rate_measurement Optional direct gyro rate (DPS) for the D-term in Angle mode
     * @param use_rate_for_d If true, uses -rate_measurement*kd instead of numerical derivative
     */
    float compute(float setpoint, float measurement, float dt,
                  float rate_measurement = 0.0f, bool use_rate_for_d = false);

private:
    PIDGains _gains;
    float _integral;
    float _prev_measurement;
    float _d_filtered;
    bool _first_run;
};

/**
 * @brief Complete 3-axis flight stabilization controller for quadcopters.
 * 
 * Translates pilot stick commands (throttle, roll, pitch, yaw) and IMU feedback
 * into stabilized motor mixing inputs ready for the ESC class.
 */
class QuadPID
{
public:
    /**
     * @brief Flight control tuning configuration for 3 axes and stick deflection limits.
     */
    struct Config
    {
        PIDGains roll_gains;          ///< Roll axis PID parameters
        PIDGains pitch_gains;         ///< Pitch axis PID parameters
        PIDGains yaw_gains;           ///< Yaw axis PID parameters
        float max_tilt_angle_deg;     ///< Max roll/pitch angle at full stick deflection (e.g. 30.0 deg)
        float max_yaw_rate_dps;       ///< Max yaw rate at full stick deflection (e.g. 200.0 DPS)
        uint16_t min_active_throttle; ///< Throttle threshold to enable integral accumulation
    };

    /**
     * @brief Constructs a QuadPID controller with specified tuning parameters.
     * @param config Flight stabilization parameters and limits.
     */
    QuadPID(const Config &config);

    /**
     * @brief Resets integrator state on all three axis PID controllers.
     */
    void reset();

    /**
     * @brief Calculates the stabilized Roll, Pitch, Yaw, and Throttle values for ESC::update().
     * @param config Output ESC configuration struct populated with stabilized motor mixing values.
     * @param imu Latest IMUData from BMI270.
     * @param dt Loop time step in seconds.
     */
    void compute(ESC::ESCConfig &config, const IMUData &imu, float dt);

private:
    Config _config;
    PIDAxis _roll_pid;
    PIDAxis _pitch_pid;
    PIDAxis _yaw_pid;

    static float clampf(float val, float min_val, float max_val);
    static float mapStickInput(int16_t raw_stick, float max_physical_val);
};