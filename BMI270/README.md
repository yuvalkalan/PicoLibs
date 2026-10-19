# BMI270

High-performance Bosch BMI270 6-Axis Inertial Measurement Unit (IMU) driver and attitude estimation filter tailored for flight controllers on the Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **BMI270** library integrates the official Bosch Sensortec driver with a specialized C++ flight control pipeline. It configures the accelerometer ($\pm 8\text{ g}$, $400\text{ Hz}$ ODR) and gyroscope ($\pm 1000^\circ/\text{s}$, $400\text{ Hz}$ ODR), disables Advance Power Saving (APS) to eliminate the $450\ \mu\text{s}$ reading latency, calibrates zero-bias offsets, and executes an integrated complementary filter to produce filtered roll/pitch angles and body rates.

## Features

- **Flight-Ready Tuning**: Preconfigured with $400\text{ Hz}$ Output Data Rate (ODR) and low-latency hardware filter profiles.
- **Low-Latency Readouts**: Disables Advanced Power Save (APS) to allow sub-millisecond I2C read cycles.
- **Drone-Frame Axis Alignment**:
  - **Roll (+)**: Banking right
  - **Pitch (+)**: Nose pitching forward/down
  - **Yaw (+)**: Clockwise rotation viewed from above
- **Complementary Attitude Filter**: Blends high-frequency rate gyro integration with drift-free gravity-vector accelerometer tilt angles ($\alpha = 0.985$).
- **One-Call Zero Calibration**: Calibrates static gyro bias and level accelerometer trim over user-defined sample counts.

---

## Hardware & Wiring

The BMI270 operates via I2C. The default 7-bit address is `0x68` (SDO tied to GND) or `0x69` (SDO tied to VDD).

```text
Raspberry Pi Pico               BMI270 Sensor Breakout
-----------------               ----------------------
3V3 (Pin 36)        --------->  VCC / VDD (1.71V - 3.6V)
GND (Pin 38)        --------->  GND
GPIO 4 (I2C0 SDA)   --------->  SDA (Pull-up enabled in driver)
GPIO 5 (I2C0 SCL)   --------->  SCL (Pull-up enabled in driver)
GND                 --------->  SDO (for 0x68 Address)
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(BMI270)

target_link_libraries(${PROJECT_NAME} PRIVATE
    BMI270
    pico_stdlib
    hardware_i2c
)
```

---

## API Reference

### Data Structures

```cpp
struct IMUData
{
    float acc_x, acc_y, acc_z; // Raw acceleration in G (sensor frame)
    float gyr_x, gyr_y, gyr_z; // Angular velocity in DPS (sensor frame)

    float roll_deg;        // Filtered roll angle in degrees (+ = bank right)
    float pitch_deg;       // Filtered pitch angle in degrees (+ = nose down)
    float roll_rate_dps;   // Roll angular rate (DPS)
    float pitch_rate_dps;  // Pitch angular rate (DPS)
    float yaw_rate_dps;    // Yaw angular rate (DPS, + = CW)
};
```

### Constructor

```cpp
BMI270(i2c_inst_t *i2c_port, uint sda_pin, uint scl_pin, uint8_t dev_addr = 0x68);
```
- `i2c_port`: Hardware I2C peripheral (`i2c0` or `i2c1`).
- `sda_pin`: GPIO pin assigned to I2C SDA.
- `scl_pin`: GPIO pin assigned to I2C SCL.
- `dev_addr`: 7-bit I2C device address (`0x68` by default).

### Public Methods

```cpp
bool init();
```
Configures I2C at $400\text{ kHz}$, initializes the Bosch firmware microcode, disables power saving, and activates the sensor at $400\text{ Hz}$ ODR. Returns `true` on success.

```cpp
void calibrate(uint16_t samples = 500);
```
Averages `samples` sensor readings while the craft is stationary on a level surface. Calculates zero-rate gyro drift and level accelerometer offsets.

```cpp
bool update(float dt = 0.0f);
```
Pulls raw accelerometer and gyroscope registers, subtracts calibration offsets, applies coordinate transformation, and computes attitude angles using the complementary filter. If `dt <= 0.0f`, `dt` is automatically measured using high-resolution hardware timers.

```cpp
IMUData getData() const;
```
Returns a copy of the latest calibrated and filtered `IMUData` structure.

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "BMI270.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint SDA_PIN = 4;
    const uint SCL_PIN = 5;

    BMI270 imu(i2c0, SDA_PIN, SCL_PIN, 0x68);

    printf("Initializing BMI270...\n");
    if (!imu.init())
    {
        printf("Failed to initialize BMI270! Check wiring.\n");
        while (true) tight_loop_contents();
    }

    printf("Calibrating (keep still and level)...\n");
    imu.calibrate(500);
    printf("Calibration complete!\n");

    while (true)
    {
        if (imu.update())
        {
            IMUData data = imu.getData();
            printf("Roll: %6.1f deg | Pitch: %6.1f deg | Rates: R=%6.1f P=%6.1f Y=%6.1f dps\n",
                   data.roll_deg, data.pitch_deg,
                   data.roll_rate_dps, data.pitch_rate_dps, data.yaw_rate_dps);
        }
        sleep_ms(10); // ~100 Hz readout
    }

    return 0;
}
```
