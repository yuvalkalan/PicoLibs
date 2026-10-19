# DShot600

High-speed digital ESC protocol controller (600 kbaud) using RP2040/RP2350 Programmable I/O (PIO) and Direct Memory Access (DMA).

---

## Overview

**DShot600** is the standard high-performance digital protocol used by modern drone and robotics Electronic Speed Controllers (ESCs). Unlike analog PWM or OneShot protocols:
- It requires no analog throttle calibration.
- Every frame includes a 4-bit CRC checksum for noise immunity.
- It operates at 600,000 bits per second ($1.67\ \mu\text{s}$ per bit, $26.7\ \mu\text{s}$ per 16-bit frame).

This library offloads 100% of the bit-timing and signal generation to a hardware **PIO state machine** and **DMA ring-buffer**. Calling `set_throttle()` updates a single 32-bit aligned memory location, and the DMA continuously streams frames to the ESC without any CPU intervention.

---

## Features

- **True Zero CPU Overhead**: Continuous circular DMA transmission paces signals precisely at the hardware level.
- **Hardware PIO Generation**: Precise pulse widths ($T_0 = 0.625\ \mu\text{s}$, $T_1 = 1.25\ \mu\text{s}$, $T_{\text{bit}} = 1.67\ \mu\text{s}$).
- **Automatic CRC Encoding**: Generates 4-bit inverted XOR checksum for every frame.
- **Full DShot Command Set**:
  - Motor beepers (`BEEP1` through `BEEP5`).
  - Motor spin direction toggles (`SPIN_DIRECTION_NORMAL`, `SPIN_DIRECTION_REVERSED`).
  - 3D flight mode toggles (`MODE_3D_ON`, `MODE_3D_OFF`).
  - Configuration persistence (`SAVE_SETTINGS`).
  - Telemetry requests (temperature, voltage, current, consumption, eRPM).
- **Scalable**: Multiple motor instances share the same PIO program via `HighPIO` caching.

---

## Hardware & Wiring

DShot signal lines connect directly to RP2040/RP2350 GPIO pins.

```text
Raspberry Pi Pico               Electronic Speed Controller (ESC)
-----------------               ---------------------------------
GND (Pin 38)        --------->  GND (Signal Ground)
GPIO 2              --------->  Motor 1 Signal (M1)
GPIO 3              --------->  Motor 2 Signal (M2)
GPIO 6              --------->  Motor 3 Signal (M3)
GPIO 7              --------->  Motor 4 Signal (M4)
```

> [!TIP]
> Ensure a clean common ground between the Pico and the ESC power distribution board to maintain clean logic edges at 600 kHz.

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(DShot600)

target_link_libraries(${PROJECT_NAME} PRIVATE
    DShot600
    HighPIO
    pico_stdlib
    hardware_pio
    hardware_dma
    hardware_clocks
)
```

---

## API Reference

### Throttle & Commands Enum (`DShot600::Cmd`)

| Value | Name | Description |
| :--- | :--- | :--- |
| `0` | `MOTOR_STOP` | Disarm / stop motor rotation |
| `1` - `5` | `BEEP1` - `BEEP5` | Audio beeps generated through motor coils |
| `6` | `ESC_INFO` | Request ESC firmware info |
| `7` / `8` | `SPIN_DIRECTION_1` / `_2` | Temporary motor direction |
| `9` / `10`| `MODE_3D_OFF` / `_ON` | 3D flight mode toggle |
| `12` | `SAVE_SETTINGS` | Save settings to ESC EEPROM (must repeat $\ge 6$ times) |
| `20` / `21`| `SPIN_DIRECTION_NORMAL` / `_REVERSED` | Permanent spin direction |
| `42` - `47`| Telemetry Commands | Request temperature, voltage, current, mAh, eRPM |
| `48` | `MIN_THROTTLE` | Minimum active motor rotation speed ($0\%$) |
| `2047` | `MAX_THROTTLE` | Maximum motor speed ($100\%$) |

### Constructor

```cpp
DShot600(PIO pio, uint sm, uint pin, int dma_chan = -1);
```
- `pio`: Hardware PIO block (`pio0` or `pio1`).
- `sm`: State machine index ($0-3$).
- `pin`: GPIO output pin number.
- `dma_chan`: DMA channel (pass `-1` to auto-claim an unused channel).

### Methods

```cpp
void init();
```
Compiles PIO clock divider for 800 kHz (10 cycles per bit), configures GPIO output, and programs the DMA channel.

```cpp
void start();
```
Starts circular DMA streaming to the ESC.

```cpp
void stop();
```
Aborts DMA transfer and disables the state machine.

```cpp
void set_throttle(uint16_t throttle, bool telemetry = false);
```
Updates throttle instantly in memory:
- `0`: Motor stopped / disarmed.
- `1` - `47`: Special command code.
- `48` - `2047`: Linear throttle output ($0\%$ to $100\%$).
- `telemetry`: When `true`, sets the DShot telemetry request bit.

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "DShot600.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint MOTOR_PIN = 2; // GPIO 2

    // Create DShot600 controller on pio0, state machine 0
    DShot600 motor(pio0, 0, MOTOR_PIN);
    motor.init();

    // Start streaming disarm signal
    motor.set_throttle(DShot600::MOTOR_STOP);
    motor.start();
    sleep_ms(2000); // Allow ESC to boot and chime

    printf("Spinning motor at minimum throttle...\n");
    motor.set_throttle(DShot600::MIN_THROTTLE); // 48
    sleep_ms(3000);

    printf("Ramping up throttle...\n");
    for (uint16_t t = DShot600::MIN_THROTTLE; t <= 500; t += 5)
    {
        motor.set_throttle(t);
        sleep_ms(20);
    }

    sleep_ms(2000);

    printf("Stopping motor...\n");
    motor.set_throttle(DShot600::MOTOR_STOP);
    motor.stop();

    while (true)
    {
        tight_loop_contents();
    }
}
```
