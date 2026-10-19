# NEO6

Interrupt-driven NMEA GPS driver for u-blox NEO-6M (and compatible) modules on Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **NEO6** library provides high-accuracy GPS positioning and time synchronization over hardware UART. Instead of busy-polling or blocking UART reads, it implements an **exclusive interrupt service routine (ISR)** and a mailbox architecture that buffers incoming `$GPRMC` and `$GPGGA` sentences.

This guarantees that incoming GPS characters are never dropped—even during intense CPU calculation loops—while updating coordinates, altitude, satellites, ground speed, heading, and atomic UTC time.

---

## Features

- **Interrupt-Driven Background Reception**: Captures incoming NMEA bytes inside hardware UART interrupts into double-buffered mailboxes.
- **Hardware Checksum Validation**: Computes and validates XOR checksums (`*XX`) before parsing.
- **High-Precision Scaled Coordinates**: Stores latitude and longitude as 32-bit signed integers scaled by $10^7$ (e.g. $32.0853000^\circ = 320,853,000$), preserving centimeter-level precision and avoiding floating-point rounding errors.
- **Altitude & Satellite Fix Quality**: Extracts 3D mean sea level altitude and tracked satellite count from `$GPGGA`.
- **Velocity & Heading**: Computes true ground speed in km/h and ground course in degrees from `$GPRMC`.
- **Real-Time Clock (RTC) Synchronization**: Formats UTC date/time into a Pico SDK `datetime_t` struct, ready to set the onboard hardware RTC.

---

## Hardware & Wiring

Standard u-blox NEO-6M modules operate at a default baud rate of **9600 baud** (8 data bits, no parity, 1 stop bit).

```text
Raspberry Pi Pico               u-blox NEO-6M Module
-----------------               --------------------
3V3 or 5V (Pin 36 or 40) -----> VCC (3.0V - 5.0V)
GND (Pin 38)        --------->  GND
GPIO 0 (UART0 TX)   --------->  RX (Optional, for commands)
GPIO 1 (UART0 RX)   <---------  TX (NMEA Stream from GPS)
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(NEO6)

target_link_libraries(${PROJECT_NAME} PRIVATE
    NEO6
    pico_stdlib
    hardware_uart
    hardware_irq
    hardware_rtc
)
```

---

## API Reference

### Data Structures

```cpp
struct __attribute__((packed)) GPSData
{
    int32_t latitude;    // Scaled by 1e7 (decimal deg = lat / 1e7)
    int32_t longitude;   // Scaled by 1e7 (decimal deg = lon / 1e7)

    uint32_t year : 6;   // Year offset from 2000 (0-63)
    uint32_t month : 4;  // Month (1-12)
    uint32_t day : 5;    // Day of month (1-31)
    uint32_t hour : 5;   // UTC hour (0-23)
    uint32_t minute : 6; // UTC minute (0-59)
    uint32_t second : 6; // UTC second (0-59)

    int16_t altitude_m;  // Altitude in meters above sea level
    uint16_t speed_kmh;  // Speed in km/h * 100
    uint16_t heading_deg;// Course in degrees * 100

    uint8_t satellites;  // Tracked satellites in fix
    bool valid;          // True if positional fix is active
};
```

### Constructor & Destructor

```cpp
NEO6(uart_inst_t *uart, uint baudrate, uint tx, uint rx);
~NEO6();
```
- `uart`: Hardware UART peripheral (`uart0` or `uart1`).
- `baudrate`: Baud rate (typically `9600`).
- `tx`: GPIO pin connected to GPS module RX.
- `rx`: GPIO pin connected to GPS module TX.

### Processing & Query Methods

```cpp
bool update();
```
Checks whether new RMC or GGA sentence mailboxes are ready, disables UART IRQ briefly to safely copy strings, validates checksums, and parses new telemetry. Returns `true` if fresh data was decoded.

```cpp
bool is_valid() const;
```
Returns `true` if the GPS has achieved a valid positional fix.

```cpp
double get_latitude() const;
double get_longitude() const;
```
Returns latitude and longitude in floating-point decimal degrees ($+ = \text{North/East}$, $- = \text{South/West}$).

```cpp
int16_t get_altitude() const;
```
Returns altitude in meters above mean sea level.

```cpp
float get_speed_kmh() const;
```
Returns speed over ground in kilometers per hour.

```cpp
float get_direction() const;
```
Returns course heading over ground in degrees ($0.0^\circ$ to $359.9^\circ$).

```cpp
uint8_t get_sat_counter() const;
```
Returns number of satellites currently used in fix solution.

```cpp
datetime_t get_datetime() const;
```
Populates a Pico SDK `datetime_t` with UTC date and time.

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/rtc.h"
#include "NEO6.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint UART_TX = 0;
    const uint UART_RX = 1;

    // Attach NEO6 to uart0 at 9600 baud
    NEO6 gps(uart0, 9600, UART_TX, UART_RX);

    printf("Waiting for GPS satellite lock...\n");

    while (true)
    {
        if (gps.update())
        {
            if (gps.is_valid())
            {
                datetime_t t = gps.get_datetime();
                printf("[%02d/%02d/%04d %02d:%02d:%02d UTC] "
                       "Lat: %.6f, Lon: %.6f | Alt: %d m | Speed: %.1f km/h | Sats: %d\n",
                       t.day, t.month, t.year, t.hour, t.min, t.sec,
                       gps.get_latitude(), gps.get_longitude(),
                       gps.get_altitude(), gps.get_speed_kmh(),
                       gps.get_sat_counter());
            }
            else
            {
                printf("Searching for satellites (Sats visible: %d)...\n",
                       gps.get_sat_counter());
            }
        }
        sleep_ms(50);
    }
}
```
