# PicoLibs

High-performance, modern C++ libraries for the Raspberry Pi Pico and Pico 2 (RP2040 & RP2350) using the Raspberry Pi Pico C/C++ SDK.

---

## Overview

**PicoLibs** is a modular collection of 22 optimized, production-ready C++ libraries for robotics, autonomous drones, long-range RF communications, digital motor actuation, navigation, and hardware management.

Every library in this repository is designed with:
- **Zero-Copy & Non-Blocking Architectures**: Heavy use of RP2040/RP2350 Programmable I/O (PIO) and Direct Memory Access (DMA) to liberate CPU cores for control algorithms.
- **Multicore Thread Safety**: Native synchronization with Pico SDK mutexes and RAII scope guards.
- **Modern C++ Design**: Clean object-oriented interfaces, strongly-typed enums, and RAII resource management.
- **Standalone Modular CMake Targets**: Each library can be consumed individually or linked into larger embedded projects.

---

## Library Catalog

The repository is organized into five functional domains:

### 1. Motion, Flight Control & Actuation

| Library | Description | Key Peripherals |
| :--- | :--- | :--- |
| [**BMI270**](BMI270/README.md) | Bosch BMI270 6-axis IMU driver with 400Hz complementary attitude filter (roll/pitch/yaw angles and angular rates). | I2C |
| [**DShot600**](DShot600/README.md) | 600 kbaud digital brushless motor ESC protocol using hardware PIO and circular DMA ring buffers. | PIO, DMA |
| [**ESC**](ESC/README.md) | 4-motor quadcopter flight mixer and ESC manager using DShot600 on a single shared PIO block. | PIO, DMA |
| [**PID**](PID/README.md) | 3-axis flight stabilization controller with anti-windup clamping and direct gyro rate injection. | Math / Logic |

### 2. Radio & Wireless Communications

| Library | Description | Key Peripherals |
| :--- | :--- | :--- |
| [**CC1101**](CC1101/README.md) | Texas Instruments Sub-1GHz RF transceiver (315/434/868/915 MHz) with packet engine and hardware filtering. | SPI, GPIO |
| [**TCPCC1101**](TCPCC1101/README.md) | Reliable TCP-like transport layer over CC1101 featuring 3-way handshakes, fragmentation, and automatic retransmissions. | SPI, Multicore |
| [**AckCC1101**](AckCC1101/README.md) | Connectionless, unsequenced single-shot datagram protocol over CC1101 with acknowledgment tracking (no retries) and strict packet bounds. | SPI, Multicore |
| [**E01C2G4M27D**](E01C2G4M27D/README.md) | High-power 2.4GHz nRF24L01+ transceiver with PA+LNA front-end and Enhanced ShockBurst™ protocol. | SPI, GPIO |

### 3. Navigation & Analog Sensing

| Library | Description | Key Peripherals |
| :--- | :--- | :--- |
| [**NEO6**](NEO6/README.md) | Interrupt-driven u-blox NEO-6M NMEA GPS driver with double-buffered mailboxes and RTC time synchronization. | UART, IRQ |
| [**ADS1115**](ADS1115/README.md) | 16-bit 4-channel analog-to-digital converter (ADC) with programmable gain and digital comparator. | I2C |

### 4. Hardware Abstraction & Peripheral Helpers

| Library | Description | Key Peripherals |
| :--- | :--- | :--- |
| [**HighI2C**](HighI2C/README.md) | Reusable high-level I2C base class with automated repeated-start bus arbitration and pull-up management. | I2C |
| [**HighSPI**](HighSPI/README.md) | Reusable high-level SPI base class with automated CSn assertion, command strobes, and burst transfers. | SPI |
| [**HighPIO**](HighPIO/README.md) | PIO instruction cache manager preventing duplicate program loading across multiple driver instances. | PIO |
| [**HighFlash**](HighFlash/README.md) | Safe, sector-isolated persistent flash memory allocator located safely beyond the application binary. | Flash (XIP) |

### 5. System, Utilities & Multicore

| Library | Description | Key Peripherals |
| :--- | :--- | :--- |
| [**MultiCore**](MultiCore/README.md) | Exception-safe C++ RAII scope guards (`ScopedMutex`, `ScopedMutexRecursive`) for Pico SDK mutexes. | Mutex |
| [**Logger**](Logger/README.md) | Multicore-safe ANSI colorized logging framework with millisecond timestamps and runtime severity filtering. | Stdio / Mutex |
| [**SerialIn**](SerialIn/README.md) | USB CDC monitor with developer hotkeys (Ctrl+C for instant BOOTSEL jump, Ctrl+D for reboot). | TinyUSB |
| [**UniqueID**](UniqueID/README.md) | Reads factory 64-bit hardware flash ID for dynamic board role configuration (e.g. Server vs. Client). | Unique ID |
| [**LedControl**](LedControl/README.md) | Non-blocking, thread-safe onboard LED blinker for status signaling and heartbeats. | GPIO, Timer |
| [**WS2812**](WS2812/README.md) | Non-blocking addressable RGB LED (WS2812 / NeoPixel) driver using PIO and DMA with predefined color palettes. | PIO, DMA |
| [**ST7789**](ST7789/README.md) | High-performance ST7789 TFT LCD driver using HighSPI, non-blocking DMA updates, and dirty-rectangle tracking. | SPI, DMA |
| [**Button**](Button/README.md) | Interrupt-driven GPIO button driver with hardware alarm debouncing and gesture detection (`CLICK`, `DOUBLE_CLICK`, `LONG_PRESS`). | GPIO, IRQ, Timer |

---

## Inter-Library Dependencies

PicoLibs components are designed to cooperate synergistically:

```mermaid
graph TD
    subgraph Communications
        TCPCC1101 --> CC1101
        AckCC1101 --> CC1101
        CC1101 --> HighSPI
        CC1101 --> Logger
        E01C2G4M27D --> HighSPI
    end

    subgraph Flight Control
        PID --> BMI270
        PID --> ESC
        ESC --> DShot600
        DShot600 --> HighPIO
    end

    subgraph Sensing & Actuation
        ADS1115 --> HighI2C
        WS2812 --> HighPIO
        ST7789 --> HighSPI
    end

    subgraph System
        Logger --> MultiCore
        TCPCC1101 --> MultiCore
        AckCC1101 --> MultiCore
        UniqueID --> Logger
    end
```

---

## Hardware & Software Requirements

- **Microcontroller**:
  - Raspberry Pi Pico (RP2040)
  - Raspberry Pi Pico 2 (RP2350)
  - Any compatible RP2040/RP2350 development board
- **Pico SDK**: Version 2.0.0 or later (tested on Pico SDK 2.3.1).
- **Toolchain**: ARM GNU Toolchain (`arm-none-eabi-gcc` 12+ or 15_2_Rel1).
- **Build System**: CMake 3.13+ and Ninja or Make.

---

## Getting Started & Building

### 1. Clone the Repository

```bash
git clone https://github.com/your-org/PicoLibs.git
cd PicoLibs
```

### 2. Configure with CMake

Ensure `PICO_SDK_PATH` is set in your environment:

```powershell
cmake -B build -G Ninja -DPICO_BOARD=pico
```

### 3. Build

Compile the executable and all static libraries:

```powershell
cmake --build build
```
Or directly using Ninja:
```powershell
ninja -C build
```

This generates:
- `build/PicoLibs.elf`
- `build/PicoLibs.uf2` (drag-and-drop onto the Pico in BOOTSEL mode)
- `build/PicoLibs.hex`
- `build/PicoLibs.bin`

---

## Quick Example: Autonomous Quadcopter Flight Stack

Here is an example combining `BMI270`, `PID`, `ESC`, `SerialIn`, and `Logger`:

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "SerialIn.h"
#include "Logger.h"
#include "BMI270.h"
#include "ESC.h"
#include "PID.h"

// Core 1 handles background serial monitor (Ctrl+C jumps to BOOTSEL)
void core1_entry()
{
    serial_core();
}

int main()
{
    stdio_init_all();
    wait_for_serial(3000);
    multicore_launch_core1(core1_entry);

    Logger::print(LogLevel::INFO, "Booting Flight Controller...\n");

    // 1. Initialize IMU
    BMI270 imu(i2c0, 4, 5);
    if (!imu.init())
    {
        Logger::print(LogLevel::CRITICAL, "IMU init failed!\n");
        while (true) tight_loop_contents();
    }
    imu.calibrate(500);

    // 2. Initialize 4-Motor DShot ESCs
    ESC::MotorsConfig m_cfg{.pin1 = 2, .pin2 = 3, .pin3 = 6, .pin4 = 7, .pio = pio0};
    ESC esc(m_cfg);
    esc.init();

    // 3. Initialize PID Regulators
    QuadPID::Config pid_cfg{
        .roll_gains  = {.kp = 2.4f, .ki = 0.04f, .kd = 1.1f, .max_i = 100.0f, .out_min = -500.0f, .out_max = 500.0f},
        .pitch_gains = {.kp = 2.4f, .ki = 0.04f, .kd = 1.1f, .max_i = 100.0f, .out_min = -500.0f, .out_max = 500.0f},
        .yaw_gains   = {.kp = 1.5f, .ki = 0.02f, .kd = 0.0f, .max_i = 50.0f,  .out_min = -300.0f, .out_max = 300.0f},
        .max_tilt_angle_deg = 30.0f,
        .max_yaw_rate_dps   = 200.0f,
        .min_active_throttle = 100
    };
    QuadPID controller(pid_cfg);

    Logger::print(LogLevel::INFO, "Flight Controller Ready.\n");

    uint64_t last_us = time_us_64();
    while (true)
    {
        uint64_t now_us = time_us_64();
        float dt = (now_us - last_us) * 1e-6f;
        last_us = now_us;

        if (imu.update(dt))
        {
            ESC::ESCConfig cmd{.throttle = 250, .roll = 0, .pitch = 0, .yaw = 0};
            controller.compute(cmd, imu.getData(), dt);
            esc.update(cmd);
        }

        sleep_us(2500); // 400 Hz control loop
    }

    return 0;
}
```

---

## License

This repository is licensed under the [MIT License](LICENSE).
