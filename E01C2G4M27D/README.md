# E01C2G4M27D

High-power 2.4GHz RF transceiver driver for the Ebyte E01C-2G4M27D (nRF24L01+ with PA & LNA) on Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **E01C2G4M27D** library provides an optimized driver for nRF24L01+ modules equipped with RF front-end power amplifiers (PA) and low-noise amplifiers (LNA). It inherits from `HighSPI` and implements Nordic's **Enhanced ShockBurst™** hardware protocol, supporting multi-pipe reception, automatic retransmissions (Auto-ACK), carrier detection, and configurable data rates up to 2 Mbps.

## Features

- **Long-Range Front-End Support**: Optimized for PA/LNA power amplifier modules providing up to $+20\text{ dBm}$ / $+27\text{ dBm}$ output power.
- **Configurable Frequencies**: 126 RF channels from $2.400\text{ GHz}$ to $2.525\text{ GHz}$ ($1\text{ MHz}$ spacing).
- **Data Rates**:
  - `0`: 1 Mbps (standard)
  - `1`: 2 Mbps (high speed)
  - `2`: 250 kbps (maximum sensitivity and range)
- **Multi-Pipe Addressing**: 6 distinct hardware receive pipes for multi-point to point networks.
- **Enhanced ShockBurst™**:
  - Automatic packet assembly and preamble generation.
  - Automatic 16-bit CRC checksum.
  - Hardware automatic acknowledgement (Auto-ACK) and packet retransmission.
- **Diagnostics**:
  - Packet Loss Counter (`PLOS_CNT`) and Retransmit Counter (`ARC_CNT`).
  - Received Power Detector (`RPD`) carrier sense.

---

## Hardware & Wiring

```text
Raspberry Pi Pico               E01C-2G4M27D (nRF24L01+ Module)
-----------------               -------------------------------
3V3 (Pin 36)*       --------->  VCC (1.9V - 3.6V)
GND (Pin 38)        --------->  GND
GPIO 16 (SPI0 MISO) <---------  MISO
GPIO 17 (SPI0 CSn)  --------->  CSN
GPIO 18 (SPI0 SCK)  --------->  SCK
GPIO 19 (SPI0 MOSI) --------->  MOSI
GPIO 14             --------->  CE (Chip Enable)
GPIO 15             <---------  IRQ (Active-low interrupt)
```

> [!CAUTION]
> High-power PA/LNA modules can draw instantaneous transmit current spikes up to $150-250\text{ mA}$. Adding a $10\ \mu\text{F} - 100\ \mu\text{F}$ electrolytic capacitor in parallel with a $0.1\ \mu\text{F}$ ceramic capacitor directly across the module's `VCC` and `GND` pins is strongly recommended to prevent brownouts.

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(E01C2G4M27D)

target_link_libraries(${PROJECT_NAME} PRIVATE
    E01C2G4M27D
    HighSPI
    pico_stdlib
    hardware_spi
)
```

---

## API Reference

### Constructor

```cpp
E01C2G4M27D(spi_inst_t *spi, uint ce, uint csn, uint sck, uint mosi, uint miso, uint irq);
```
- `spi`: Hardware SPI peripheral (`spi0` or `spi1`).
- `ce`: GPIO pin connected to CE.
- `csn`: GPIO pin connected to CSN.
- `sck`, `mosi`, `miso`: SPI bus GPIO pins.
- `irq`: Active-low interrupt GPIO pin.

### Configuration Methods

```cpp
void init();
```
Initializes SPI at $10\text{ MHz}$, resets registers, enables Auto-ACK and 16-bit CRC.

```cpp
void set_channel(uint8_t channel);
```
Sets the frequency channel ($0-125$). Frequency is $2400 + \text{channel}\text{ MHz}$.

```cpp
void set_PA_level(uint8_t level);
```
Sets internal RF output power:
- `0`: Minimum ($-18\text{ dBm}$)
- `1`: Low ($-12\text{ dBm}$)
- `2`: High ($-6\text{ dBm}$)
- `3`: Maximum ($0\text{ dBm}$, boosted up to $+20\text{ dBm}$ by external PA)

```cpp
void set_data_rate(uint8_t rate);
```
- `0`: 1 Mbps
- `1`: 2 Mbps
- `2`: 250 kbps (recommended for maximum range)

### Addressing & Mode Control

```cpp
void open_writing_pipe(const uint8_t *address);
```
Sets the 5-byte target transmit address.

```cpp
void open_reading_pipe(uint8_t number, const uint8_t *address);
```
Configures receive address for pipe `number` ($0$ through $5$).

```cpp
void start_listening();
void stop_listening();
```
Switches between active receiver mode (`start_listening`) and transmitter/standby mode (`stop_listening`).

### Data Transfer

```cpp
bool write(const void *buf, uint8_t len);
```
Transmits up to 32 bytes of payload. Waits for hardware Auto-ACK. Returns `true` if transmission succeeded and ACK was received.

```cpp
bool available();
```
Checks if received data packets are waiting in the RX FIFO.

```cpp
void read(void *buf, uint8_t len);
```
Pulls received payload bytes from the RX FIFO into user buffer.

---

## Example Usage

### Transmitter Example

```cpp
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "E01C2G4M27D.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint8_t pipe_address[5] = {'R', 'x', 'A', 'A', '1'};

    E01C2G4M27D radio(spi0, 14, 17, 18, 19, 16, 15);
    radio.init();
    radio.set_channel(76);              // 2476 MHz
    radio.set_data_rate(2);             // 250 kbps
    radio.set_PA_level(3);              // Max power
    radio.open_writing_pipe(pipe_address);
    radio.stop_listening();

    int count = 0;
    while (true)
    {
        char msg[32];
        snprintf(msg, sizeof(msg), "Hello #%d", count++);

        if (radio.write(msg, strlen(msg) + 1))
        {
            printf("ACK received! Delivered: %s\n", msg);
        }
        else
        {
            printf("Transmission failed (no ACK)\n");
        }

        sleep_ms(1000);
    }
}
```

### Receiver Example

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "E01C2G4M27D.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint8_t pipe_address[5] = {'R', 'x', 'A', 'A', '1'};

    E01C2G4M27D radio(spi0, 14, 17, 18, 19, 16, 15);
    radio.init();
    radio.set_channel(76);
    radio.set_data_rate(2);
    radio.open_reading_pipe(1, pipe_address);
    radio.start_listening();

    printf("Listening on 2476 MHz...\n");
    while (true)
    {
        if (radio.available())
        {
            char buffer[32] = {0};
            radio.read(buffer, sizeof(buffer));
            printf("Received: %s\n", buffer);
        }
        sleep_ms(1);
    }
}
```
