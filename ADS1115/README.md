# ADS1115

High-precision 16-bit 4-channel Analog-to-Digital Converter (ADC) driver for the Raspberry Pi Pico (RP2040 / RP2350) using the Raspberry Pi Pico C/C++ SDK.

---

## Overview

The **ADS1115** library provides a clean C++ interface to configure and read voltages from Texas Instruments ADS1115 ADCs over I2C. It inherits from `HighI2C`, providing robust I2C communications with support for both single-ended and differential measurements, programmable gain amplifier (PGA) ranges, selectable data conversion rates (8 SPS to 860 SPS), and hardware comparator thresholds.

## Features

- **16-Bit Resolution**: Accurate low-noise analog voltage acquisition.
- **4 Single-Ended or 2 Differential Channels**: Selectable dynamically per conversion.
- **Programmable Gain Amplifier (PGA)**: 6 input voltage ranges:
  - $\pm 6.144\text{ V}$
  - $\pm 4.096\text{ V}$
  - $\pm 2.048\text{ V}$ (Default)
  - $\pm 1.024\text{ V}$
  - $\pm 0.512\text{ V}$
  - $\pm 0.256\text{ V}$
- **Configurable Data Rates**: 8, 16, 32, 64, 128 (default), 250, 475, and 860 SPS.
- **Auto-Calculated Conversion Delays**: Ensures conversion completion before reading without busy-polling timeouts.
- **Digital Window / Traditional Comparator**: Supports active-low / active-high ALERT pin assertions.
- **Voltage Conversion Helper**: Converts raw 16-bit signed counts into calculated Volts.

---

## Hardware & Wiring

The ADS1115 supports four selectable I2C 7-bit slave addresses set by connecting the `ADDR` pin:

| ADDR Connection | I2C Address (Hex) | Macro |
| :--- | :--- | :--- |
| **GND** | `0x48` | `ADS1115_ADDRESS_GND` |
| **VDD** | `0x49` | `ADS1115_ADDRESS_VDD` |
| **SDA** | `0x4A` | `ADS1115_ADDRESS_SDA` |
| **SCL** | `0x4B` | `ADS1115_ADDRESS_SCL` |

### Pinout Connections

```text
Raspberry Pi Pico               ADS1115 Module
-----------------               --------------
3V3 (Pin 36)        --------->  VDD (2.0V - 5.5V)
GND (Pin 38)        --------->  GND
GPIO 4 (I2C0 SDA)   --------->  SDA  (Pull-up enabled in driver)
GPIO 5 (I2C0 SCL)   --------->  SCL  (Pull-up enabled in driver)
GND                 --------->  ADDR (0x48 Address)
```

> [!NOTE]
> When measuring inputs, analog input voltages must not exceed `VDD + 0.3V` or drop below `GND - 0.3V`, regardless of the selected PGA range.

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(ADS1115)

target_link_libraries(${PROJECT_NAME} PRIVATE
    ADS1115
    pico_stdlib
    hardware_i2c
)
```

---

## API Reference

### Constructor

```cpp
ADS1115(i2c_inst_t *i2c, uint sda, uint scl, uint baudrate, uint8_t address = ADS1115_ADDRESS_GND);
```

- `i2c`: Hardware I2C instance (`i2c0` or `i2c1`).
- `sda`: GPIO pin number for SDA.
- `scl`: GPIO pin number for SCL.
- `baudrate`: Bus speed in Hz (e.g. `400000` for 400 kHz fast mode).
- `address`: 7-bit device address (`0x48` by default).

### Initialization & Configuration

```cpp
void init();
```
Initializes the underlying Pico I2C peripheral and enables GPIO pull-ups.

```cpp
void set_gain(Pga gain);
```
Sets the full-scale PGA range (`PGA_6_144V`, `PGA_4_096V`, `PGA_2_048V`, `PGA_1_024V`, `PGA_0_512V`, `PGA_0_256V`).

```cpp
void set_data_rate(DataRate rate);
```
Sets conversion data rate (`RATE_8_SPS`, `RATE_16_SPS`, `RATE_32_SPS`, `RATE_64_SPS`, `RATE_128_SPS`, `RATE_250_SPS`, `RATE_475_SPS`, `RATE_860_SPS`).

```cpp
void set_mode(Mode mode);
```
Sets operation mode (`MODE_SINGLE_SHOT` or `MODE_CONTINUOUS`).

### Reading Data

```cpp
int16_t read_single_ended(uint8_t channel);
```
Reads a single-ended analog channel (`0`, `1`, `2`, or `3`). Returns signed 16-bit ADC count.

```cpp
int16_t read_differential(Mux mux_config);
```
Performs a differential conversion between selected analog inputs:
- `MUX_DIFF_AIN0_AIN1`: $V_{AIN0} - V_{AIN1}$
- `MUX_DIFF_AIN0_AIN3`: $V_{AIN0} - V_{AIN3}$
- `MUX_DIFF_AIN1_AIN3`: $V_{AIN1} - V_{AIN3}$
- `MUX_DIFF_AIN2_AIN3`: $V_{AIN2} - V_{AIN3}$

```cpp
float compute_volts(int16_t adc_val);
```
Calculates input voltage based on the active PGA range:
$$\text{Voltage} = \text{adc\_val} \times \left(\frac{\text{FSR}}{32768}\right)$$

### Comparator

```cpp
void set_comparator_config(CompMode mode, CompPol pol, CompLat lat, CompQue que);
void set_thresholds(int16_t lo_thresh, int16_t hi_thresh);
```
Configures the ALERT/RDY pin thresholds and comparator latching behavior.

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "ADS1115.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint SDA_PIN = 4;
    const uint SCL_PIN = 5;
    const uint BAUDRATE = 400000; // 400 kHz

    ADS1115 adc(i2c0, SDA_PIN, SCL_PIN, BAUDRATE, ADS1115_ADDRESS_GND);
    adc.init();

    // Configure for +/- 4.096V range and 250 SPS
    adc.set_gain(ADS1115::PGA_4_096V);
    adc.set_data_rate(ADS1115::RATE_250_SPS);

    while (true)
    {
        // Read single-ended Channel 0
        int16_t raw0 = adc.read_single_ended(0);
        float v0 = adc.compute_volts(raw0);

        // Read differential Channel 0 vs Channel 1
        int16_t raw_diff = adc.read_differential(ADS1115::MUX_DIFF_AIN0_AIN1);
        float v_diff = adc.compute_volts(raw_diff);

        printf("AIN0: %6d counts (%.4f V) | DIFF(0-1): %6d counts (%.4f V)\n", 
               raw0, v0, raw_diff, v_diff);

        sleep_ms(500);
    }

    return 0;
}
```
