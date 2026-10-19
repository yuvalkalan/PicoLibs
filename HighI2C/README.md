# HighI2C

High-level, reusable I2C peripheral hardware wrapper class for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

Writing reliable I2C sensor drivers directly with low-level SDK calls often leads to repetitive boilerplate code: packing register pointers with payloads, handling repeated-start (`nostop = true`) bus arbitration, and setting up internal pull-up resistors.

**HighI2C** is an extensible C++ base class that wraps the Pico SDK `hardware_i2c` subsystem, providing standardized, clean read and write transactions for byte-level and burst operations. It is used as the foundation for sensor drivers such as `ADS1115`.

## Features

- **Automatic Safe Single-Run Bus Initialization**: Tracks hardware bus initialization state (`i2c0`, `i2c1`). When multiple sensors or devices share the same I2C bus, calling `init_i2c()` only initializes the peripheral hardware and GPIO lines on the first call, preventing disruptive re-initialization.
- **Convenient Transaction Primitives**:
  - `write_command()`: Transmits raw opcode without register pointers.
  - `write_single_byte()`: Writes an 8-bit value to a target register in a single continuous frame.
  - `read_single_byte()`: Issues repeated start without releasing bus arbitration to read register contents.
  - `write_burst()`: Supports contiguous single-buffer burst transfers or separated address/data transfers.
  - `read_burst()`: Reads arbitrary multi-byte payloads.
- **Automatic Pin Configuration**: Initializes GPIO functions and activates internal pull-ups on SDA and SCL.

---

## Hardware & Wiring

```text
Raspberry Pi Pico               I2C Target Device
-----------------               -----------------
3V3 (Pin 36)        --------->  VCC (Power)
GND (Pin 38)        --------->  GND
GPIO x (SDA)        --------->  SDA (Internal pull-ups enabled)
GPIO y (SCL)        --------->  SCL (Internal pull-ups enabled)
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(HighI2C)

target_link_libraries(${PROJECT_NAME} PRIVATE
    HighI2C
    pico_stdlib
    hardware_i2c
)
```

---

## API Reference

### Constructor

```cpp
HighI2C(i2c_inst_t *i2c, uint8_t device_address, uint sda, uint scl, uint baudrate);
```

- `i2c`: Hardware peripheral instance (`i2c0` or `i2c1`).
- `device_address`: 7-bit slave address.
- `sda`: GPIO pin number for SDA line.
- `scl`: GPIO pin number for SCL line.
- `baudrate`: Clock speed in Hz (e.g. `100000` for 100 kHz standard mode, `400000` for 400 kHz fast mode).

### Bus Initialization & State Query

```cpp
void init_i2c(bool force = false);
```
Initializes the physical I2C peripheral at the specified baud rate, sets pin functions to `GPIO_FUNC_I2C`, and enables internal pull-ups.
- **First call for a bus** (`i2c0` or `i2c1`): Configures the peripheral and pins.
- **Subsequent calls on the same bus**: Safely skipped with zero bus disturbance.
- **`force = true`**: Forces re-initialization of the hardware bus even if previously initialized.

```cpp
static bool is_bus_initialized(i2c_inst_t *i2c);
```
Returns `true` if the specified hardware I2C bus (`i2c0` or `i2c1`) has already been initialized.

```cpp
static void reset_bus_state(i2c_inst_t *i2c);
```
Resets the initialization tracker for the specified bus.

### Methods (Protected)

```cpp
void write_command(uint8_t cmd);
```
Sends a single command byte with no associated register address.

```cpp
void write_single_byte(uint8_t reg_address, const uint8_t data);
```
Packs the register address and data byte into a 2-byte frame and sends them in one continuous I2C write transaction.

```cpp
uint8_t read_single_byte(uint8_t reg_address);
```
Writes the target register address with `nostop = true`, keeps control of the bus, and reads one response byte.

```cpp
void write_burst(uint8_t reg_address, const uint8_t *buffer, size_t bytes, bool single_buffer = true);
```
Transmits a multi-byte buffer to a register. When `single_buffer` is `true`, allocates a contiguous buffer and transmits the entire transaction in a single uninterrupted frame.

```cpp
void read_burst(uint8_t reg_address, uint8_t *buffer, size_t bytes);
```
Writes the target register address with repeated start and reads `bytes` into the destination buffer.

---

## Example Usage: Creating a Custom Sensor Driver

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "HighI2C.h"

// Example: Simple driver for a hypothetical temperature sensor (e.g., TMP102)
class TMP102 : public HighI2C
{
public:
    TMP102(i2c_inst_t *i2c, uint sda, uint scl)
        : HighI2C(i2c, 0x48, sda, scl, 400000) {}

    void init()
    {
        init_i2c();
    }

    float read_temperature_c()
    {
        uint8_t raw[2];
        read_burst(0x00, raw, 2); // Read 2 bytes from Temp Register (0x00)
        int16_t temp_counts = (raw[0] << 4) | (raw[1] >> 4);
        if (temp_counts > 0x7FF) temp_counts -= 0x1000;
        return temp_counts * 0.0625f;
    }
};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    TMP102 sensor(i2c0, 4, 5);
    sensor.init();

    while (true)
    {
        printf("Temperature: %.2f C\n", sensor.read_temperature_c());
        sleep_ms(1000);
    }
}
```
