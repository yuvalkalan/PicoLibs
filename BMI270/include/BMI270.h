#pragma once
#include "pico/stdlib.h"
#include "hardware/i2c.h"

#ifdef __cplusplus
extern "C"
{
#endif
#include "bmi2.h"
#include "bmi270_lib.h"
#ifdef __cplusplus
}
#endif

/**
 * @brief Structured IMU telemetry data containing calibrated linear accelerations,
 *        angular velocities, and filtered Euler angles/rates for flight control.
 */
struct IMUData
{
    float acc_x, acc_y, acc_z; ///< Acceleration in G (sensor frame)
    float gyr_x, gyr_y, gyr_z; ///< Angular velocity in DPS (sensor frame)

    // Drone-frame orientation and angular rates (matching ESC sign conventions):
    // Roll  (+) = banking right
    // Pitch (+) = nose tilting forward/down
    // Yaw   (+) = rotating right (CW viewed from top)
    float roll_deg;        ///< Filtered attitude roll angle in degrees (+ = banking right)
    float pitch_deg;       ///< Filtered attitude pitch angle in degrees (+ = nose down)
    float roll_rate_dps;   ///< Roll rate in degrees per second
    float pitch_rate_dps;  ///< Pitch rate in degrees per second
    float yaw_rate_dps;    ///< Yaw rate in degrees per second (+ = CW rotation)
};

/**
 * @brief Context structure passed to Bosch sensor API I2C wrappers.
 */
struct Bmi270I2cContext
{
    i2c_inst_t *i2c_port;  ///< Hardware I2C port pointer
    uint8_t dev_addr;      ///< 7-bit device I2C address
};

/**
 * @brief High-performance driver for Bosch BMI270 6-axis Inertial Measurement Unit (IMU).
 * 
 * Provides hardware initialization, sensor calibration, and a 400Hz complementary filter
 * pipeline mapping raw sensor axes to drone-frame attitude and angular rates.
 */
class BMI270
{
public:
    /**
     * @brief Constructs a BMI270 IMU instance.
     * @param i2c_port Hardware I2C instance (i2c0 or i2c1).
     * @param sda_pin GPIO pin number for I2C data (SDA).
     * @param scl_pin GPIO pin number for I2C clock (SCL).
     * @param dev_addr 7-bit I2C address (0x68 with SDO to GND, 0x69 with SDO to VDD).
     */
    BMI270(i2c_inst_t *i2c_port, uint sda_pin, uint scl_pin, uint8_t dev_addr = 0x68);

    /**
     * @brief Initializes hardware I2C at 400kHz, uploads Bosch config file,
     *        disables advance power saving (APS), and configures 400Hz ODR.
     * @return true if BMI270 initialization was successful, false otherwise.
     */
    bool init();

    /**
     * @brief Calibrates gyro biases and level accelerometer offsets.
     *        Keep the quadcopter stationary and level during calibration.
     * @param samples Number of samples to average.
     */
    void calibrate(uint16_t samples = 500);

    /**
     * @brief Reads raw sensor data and updates the complementary filter.
     * @param dt Time step in seconds since last update (if <= 0, computed automatically).
     * @return true if read succeeded.
     */
    bool update(float dt = 0.0f);

    /**
     * @brief Returns the latest processed IMU data and attitude estimates.
     * @return Copy of the current IMUData struct.
     */
    IMUData getData() const;

private:
    i2c_inst_t *_i2c_port;
    uint _sda_pin;
    uint _scl_pin;
    uint8_t _dev_addr;

    Bmi270I2cContext _i2c_ctx;
    struct bmi2_dev _bmi;
    struct bmi2_sens_data _sensor_data;
    IMUData _data;

    // Calibration offsets
    float _gyr_offset_x, _gyr_offset_y, _gyr_offset_z;
    float _roll_acc_offset, _pitch_acc_offset;

    // Timing & Complementary filter coefficient
    uint64_t _last_update_us;
    float _alpha;

    static int8_t i2c_read_wrapper(uint8_t reg_addr, uint8_t *reg_data, uint32_t len, void *intf_ptr);
    static int8_t i2c_write_wrapper(uint8_t reg_addr, const uint8_t *reg_data, uint32_t len, void *intf_ptr);
    static void delay_us_wrapper(uint32_t period, void *intf_ptr);
};