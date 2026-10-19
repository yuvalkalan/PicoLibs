# ESC

Multi-motor Electronic Speed Controller (ESC) manager and quadcopter flight mixer using DShot600 digital protocol on Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **ESC** library coordinates 4 brushless motors on a quadcopter frame. It drives all four ESCs concurrently using independent state machines on a single hardware PIO block with the `DShot600` protocol.

It implements the flight mixing matrix translating pilot or PID controller inputs (Throttle, Pitch, Roll, Yaw) into individual motor commands with automatic bounds clamping.

---

## Motor Geometry & Mixing Sign Conventions

The quadcopter mixer assumes a standard Quad-X configuration with the following motor positions and rotations:

```text
       Front
  M2 (CW)    M4 (CCW)
     \          /
      \  Pico  /
       \      /
     /          \
  M1 (CCW)   M3 (CW)
        Rear
```

| Motor | Position | Rotation | Mixing Formula |
| :---: | :---: | :---: | :--- |
| **M1** | Rear Left | CCW | `throttle + pitch + roll + yaw` |
| **M2** | Front Left | CW | `throttle - pitch + roll - yaw` |
| **M3** | Rear Right | CW | `throttle + pitch - roll - yaw` |
| **M4** | Front Right | CCW | `throttle - pitch - roll + yaw` |

### Axis Sign Conventions

- **Throttle (+)**: Increases baseline thrust across all four motors.
- **Roll (+)**: Banks right $\rightarrow$ Left motors (M1, M2) speed up, Right motors (M3, M4) slow down.
- **Pitch (+)**: Pitches nose down $\rightarrow$ Rear motors (M1, M3) speed up, Front motors (M2, M4) slow down.
- **Yaw (+)**: Rotates clockwise viewed from top $\rightarrow$ CCW motors (M1, M4) speed up, CW motors (M2, M3) slow down.

---

## Hardware & Wiring

All 4 motor signal pins must be assigned to valid GPIO pins on the Pico. Power for the ESCs is supplied directly by the flight battery.

```text
Raspberry Pi Pico               4-in-1 ESC or Individual ESCs
-----------------               -----------------------------
GND (Pin 38)        --------->  ESC Signal Ground
GPIO 2              --------->  Motor 1 (Rear Left)
GPIO 3              --------->  Motor 2 (Front Left)
GPIO 6              --------->  Motor 3 (Rear Right)
GPIO 7              --------->  Motor 4 (Front Right)
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(ESC)

target_link_libraries(${PROJECT_NAME} PRIVATE
    ESC
    DShot600
    HighPIO
    pico_stdlib
    hardware_pio
    hardware_dma
)
```

---

## API Reference

### Data Structures

```cpp
struct MotorsConfig
{
    uint8_t pin1; ///< GPIO pin for Motor 1 (Rear Left, CCW)
    uint8_t pin2; ///< GPIO pin for Motor 2 (Front Left, CW)
    uint8_t pin3; ///< GPIO pin for Motor 3 (Rear Right, CW)
    uint8_t pin4; ///< GPIO pin for Motor 4 (Front Right, CCW)
    PIO pio;      ///< PIO hardware block (pio0 or pio1)
};

struct ESCConfig
{
    uint16_t throttle; ///< Base throttle demand (0 to 1999)
    int16_t roll;      ///< Roll demand (-999 to +1000)
    int16_t pitch;     ///< Pitch demand (-999 to +1000)
    int16_t yaw;       ///< Yaw demand (-999 to +1000)
};
```

### Constructor & Methods

```cpp
ESC(const MotorsConfig &config);
```
Allocates 4 `DShot600` instances across state machines 0, 1, 2, and 3 of the specified PIO block.

```cpp
void init();
```
Initializes all 4 state machines, arms each motor at throttle 0, starts continuous DMA transmission, and waits 2 seconds for ESC boot chimes to complete.

```cpp
void update(const ESCConfig &config);
```
Calculates motor mixing equations, clamps each motor's signal between `MIN_THROTTLE` (48) and `MAX_THROTTLE` (2047), and updates motor speeds instantly in DMA memory.

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "ESC.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    ESC::MotorsConfig motors_cfg{
        .pin1 = 2,    // Rear Left
        .pin2 = 3,    // Front Left
        .pin3 = 6,    // Rear Right
        .pin4 = 7,    // Front Right
        .pio = pio0
    };

    ESC esc(motors_cfg);

    printf("Arming ESCs...\n");
    esc.init(); // Wait 2s for ESC arming chimes
    printf("ESCs armed!\n");

    // Idle spin all 4 motors
    ESC::ESCConfig flight_cmd{
        .throttle = 100, // Low idle throttle
        .roll = 0,
        .pitch = 0,
        .yaw = 0
    };

    esc.update(flight_cmd);
    sleep_ms(3000);

    // Apply pitch forward correction
    flight_cmd.pitch = 50;
    esc.update(flight_cmd);
    sleep_ms(2000);

    // Disarm
    flight_cmd.throttle = 0;
    flight_cmd.pitch = 0;
    esc.update(flight_cmd);

    while (true)
    {
        tight_loop_contents();
    }
}
```
