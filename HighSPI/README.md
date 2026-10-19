# HighSPI

Reusable, high-level SPI hardware wrapper class for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

Communicating with high-speed SPI devices (such as RF transceivers, flash memories, or display controllers) requires precise chip-select management, strobe commands, register addressing, and burst transfers.

**HighSPI** is an extensible C++ base class that encapsulates the Pico SDK `hardware_spi` subsystem. It provides standardized, robust transactions for byte-level registers, burst payloads, and single-byte strobes while automating GPIO setup and chip-select (CSn) assertion.

It serves as the base class for transceiver drivers including `CC1101` and `E01C2G4M27D`.

---

## Features

- **Safe Single-Run Bus Initialization**: Automatically tracks physical bus state (`spi0` / `spi1`) in an interrupt-safe manner; shared peripheral clock and MISO/MOSI/SCK pin muxing are initialized only on the first call, while each device instance's dedicated CSn pin is always safely initialized and driven high (inactive).
- **Extensible Base Architecture**: Designed for inheritance by SPI sensor and transceiver drivers.
- **Automated Chip Select (CSn)**: Handles active-low assertion (`select()`) and release (`deselect()`) around every transaction.
- **Hardware Strobe Support**: Transmits a single command byte and simultaneously captures the status response byte (`strobe()`).
- **Single-Byte & Burst Transfers**:
  - `write_single_byte()` / `read_single_byte()`
  - `write_burst()` / `read_burst()`
- **Pin & Clock Initialization**: Configures GPIO muxing for MISO, MOSI, and SCK, initializes CSn as a high output, and configures hardware baud rates up to tens of megahertz.

---

## Hardware & Wiring

```text
Raspberry Pi Pico               SPI Target Device
-----------------               -----------------
3V3 (Pin 36)        --------->  VCC (Power)
GND (Pin 38)        --------->  GND
GPIO x (MISO / RX)  <---------  MISO / SDO / SO
GPIO y (CSn)        --------->  CSn / SS (Active-low, per-device)
GPIO z (SCK)        --------->  SCK / CLK (Shared bus)
GPIO w (MOSI / TX)  --------->  MOSI / SDI / SI (Shared bus)
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(HighSPI)

target_link_libraries(${PROJECT_NAME} PRIVATE
    HighSPI
    pico_stdlib
    hardware_spi
)
```

---

## API Reference

### Constructor

```cpp
HighSPI(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint baudrate);
```

- `spi`: Hardware SPI peripheral instance (`spi0` or `spi1`).
- `miso`: GPIO pin assigned to MISO (RX).
- `csn`: GPIO pin assigned to Chip Select (active-low).
- `sck`: GPIO pin assigned to Clock.
- `mosi`: GPIO pin assigned to MOSI (TX).
- `baudrate`: Target clock frequency in Hz (e.g. `10000000` for 10 MHz).

### Methods (Public)

```cpp
void init_spi(bool force = false);
```
Initializes the physical SPI peripheral and MISO/MOSI/SCK pins on the first run for the designated SPI bus (`spi0` or `spi1`). Always initializes and deasserts the instance's `csn` pin to ensure bus stability.
- **First call for a bus**: Configures SPI baud rate, pin muxing, and CSn.
- **Subsequent calls on the same bus**: Skips re-initializing shared SPI hardware, only configures the calling instance's CSn pin.
- **`force = true`**: Forces re-initialization of the shared SPI hardware peripheral even if previously initialized.

```cpp
static bool is_bus_initialized(spi_inst_t *spi);
```
Returns `true` if the specified hardware SPI bus (`spi0` or `spi1`) has already been initialized.

```cpp
static void reset_bus_state(spi_inst_t *spi);
```
Resets the initialization tracker for the specified bus.

### Methods (Protected)

```cpp
uint8_t strobe(uint8_t cmd);
```
Asserts CSn low, sends a 1-byte command opcode, reads back the status byte returned during the exchange, and deasserts CSn.

```cpp
void write_single_byte(uint8_t address, const uint8_t data);
```
Asserts CSn, transmits the target address byte followed by the data byte, and deasserts CSn.

```cpp
uint8_t read_single_byte(uint8_t address);
```
Asserts CSn, transmits the target address byte, clocks out one dummy byte (`0x00`) to read the response byte, and deasserts CSn.

```cpp
void write_burst(uint8_t address, const uint8_t *buffer, size_t bytes);
```
Asserts CSn, transmits the address/command byte, writes the `buffer` of `bytes`, and deasserts CSn.

```cpp
void read_burst(uint8_t address, uint8_t *buffer, uint8_t bytes);
```
Asserts CSn, transmits the address/command byte, reads `bytes` into `buffer`, and deasserts CSn.

```cpp
void select();
void deselect();
```
Inline helpers to pull CSn low (active) and high (inactive).

---

## Example Usage: Creating a Custom SPI Driver

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "HighSPI.h"

// Example: Simple driver for a hypothetical SPI barometer / sensor
class SimpleSpiSensor : public HighSPI
{
public:
    SimpleSpiSensor(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi)
        : HighSPI(spi, miso, csn, sck, mosi, 10000000) {} // 10 MHz

    void init()
    {
        init_spi();
    }

    uint8_t get_device_id()
    {
        // 0x80 read flag + 0x00 WHO_AM_I register
        return read_single_byte(0x80 | 0x00);
    }
};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    SimpleSpiSensor sensor(spi0, 16, 17, 18, 19);
    sensor.init();

    printf("Device WHO_AM_I: 0x%02X\n", sensor.get_device_id());

    while (true)
    {
        tight_loop_contents();
    }
}
```
