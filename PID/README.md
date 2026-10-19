# PID

Discrete 3-axis PID flight stabilization controller and discrete axis regulator for quadcopters on Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **PID** library provides high-performance flight stabilization algorithms connecting the `BMI270` IMU sensor with the `ESC` motor mixer. It contains:
1. **`PIDAxis`**: Single-axis discrete PID controller featuring:
   - Anti-windup integral clamping (`max_i`).
   - Derivative-on-measurement (eliminates derivative kick on setpoint step changes).
   - Direct gyroscope rate injection for the D-term in angle stabilization mode.
2. **`QuadPID`**: Full 3-axis flight controller coordinating roll, pitch, and yaw:
   - Converts pilot stick inputs into target tilt angles (Roll/Pitch) and angular rates (Yaw).
   - Enforces ground disarm protection (freezes integral accumulation when throttle is below `min_active_throttle`).
   - Produces outputs clamped and mapped directly into `ESC::ESCConfig`.

---

## Control Pipeline Architecture

```text
 Pilot Inputs (RC Sticks)                BMI270 IMU
 ------------------------                ----------
 - Throttle: [0, 1999]                   - roll_deg, pitch_deg
 - Roll:     [-1000, 999]                - roll_rate_dps, pitch_rate_dps, yaw_rate_dps
 - Pitch:    [-1000, 999]                               │
 - Yaw:      [-1000, 999]                               │
             │                                           │
             ▼                                           ▼
       ┌───────────────────────────────────────────────────────┐
       │                      QuadPID                          │
       │  1. Map Stick -> Target Angles & Yaw Rate             │
       │  2. Compute Errors                                    │
       │  3. PIDAxis (Roll, Pitch, Yaw) with Anti-Windup       │
       └──────────────────────────┬────────────────────────────┘
                                  │
                                  ▼
                         ESC::ESCConfig Output
                         ---------------------
                         - throttle: [0, 1999]
                         - roll:     [-1000, 999]
                         - pitch:    [-1000, 999]
                         - yaw:      [-1000, 999]
                                  │
                                  ▼
                             ESC::update()
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(PID)

target_link_libraries(${PROJECT_NAME} PRIVATE
    PID
    BMI270
    ESC
    DShot600
    HighPIO
    pico_stdlib
)
```

---

## API Reference

### Data Structures

```cpp
struct PIDGains
{
    float kp;      ///< Proportional gain
    float ki;      ///< Integral gain
    float kd;      ///< Derivative gain
    float max_i;   ///< Integral saturation cap (anti-windup limit)
    float out_min; ///< Lower clamp limit (-1000.0f)
    float out_max; ///< Upper clamp limit (+999.0f)
};

struct QuadPID::Config
{
    PIDGains roll_gains;          ///< Roll axis tuning parameters
    PIDGains pitch_gains;         ///< Pitch axis tuning parameters
    PIDGains yaw_gains;           ///< Yaw rate tuning parameters
    float max_tilt_angle_deg;     ///< Target angle at full stick deflection (e.g. 30.0 deg)
    float max_yaw_rate_dps;       ///< Target yaw rate at full stick deflection (e.g. 200.0 deg/s)
    uint16_t min_active_throttle; ///< Throttle threshold before I-term starts integrating
};
```

### `PIDAxis` Methods

```cpp
PIDAxis(const PIDGains &gains);
void setGains(const PIDGains &gains);
void reset();
float compute(float setpoint, float measurement, float dt,
              float rate_measurement = 0.0f, bool use_rate_for_d = false);
```
- When `use_rate_for_d` is `true`, uses the direct rate gyro measurement `-rate_measurement * kd`, which prevents noise amplification from numerical finite differences.

### `QuadPID` Methods

```cpp
QuadPID(const Config &config);
void reset();
void compute(ESC::ESCConfig &config, const IMUData &imu, float dt);
```
- Reads desired stick inputs from `config`, updates roll, pitch, and yaw PID loops against `imu`, and writes the stabilized correction values back into `config`.

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "BMI270.h"
#include "ESC.h"
#include "PID.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    // 1. Setup QuadPID configuration
    QuadPID::Config pid_cfg{
        .roll_gains  = {.kp = 2.5f, .ki = 0.05f, .kd = 1.2f, .max_i = 100.0f, .out_min = -500.0f, .out_max = 500.0f},
        .pitch_gains = {.kp = 2.5f, .ki = 0.05f, .kd = 1.2f, .max_i = 100.0f, .out_min = -500.0f, .out_max = 500.0f},
        .yaw_gains   = {.kp = 1.8f, .ki = 0.02f, .kd = 0.0f, .max_i = 50.0f,  .out_min = -300.0f, .out_max = 300.0f},
        .max_tilt_angle_deg = 30.0f,
        .max_yaw_rate_dps   = 200.0f,
        .min_active_throttle = 100
    };

    QuadPID controller(pid_cfg);

    // 2. Setup IMU and ESCs
    BMI270 imu(i2c0, 4, 5);
    imu.init();
    imu.calibrate(500);

    ESC::MotorsConfig motors_cfg{.pin1 = 2, .pin2 = 3, .pin3 = 6, .pin4 = 7, .pio = pio0};
    ESC esc(motors_cfg);
    esc.init();

    printf("Starting control loop...\n");

    uint64_t last_time = time_us_64();
    while (true)
    {
        uint64_t now = time_us_64();
        float dt = (now - last_time) * 1e-6f;
        last_time = now;

        if (imu.update(dt))
        {
            IMUData imu_data = imu.getData();

            // Desired setpoints from pilot sticks
            ESC::ESCConfig flight_cmd{
                .throttle = 350, // Hover throttle demand
                .roll = 0,       // Level roll demand
                .pitch = 0,      // Level pitch demand
                .yaw = 0         // 0 dps yaw rate demand
            };

            // Run stabilization algorithm
            controller.compute(flight_cmd, imu_data, dt);

            // Output mixed speeds to motors
            esc.update(flight_cmd);
        }

        sleep_us(2500); // ~400 Hz flight loop
    }
}
```
