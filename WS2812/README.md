# WS2812

High-performance, non-blocking addressable RGB LED (WS2812 / WS2812B / NeoPixel) driver using RP2040/RP2350 PIO and DMA.

---

## Overview

Controlling addressable WS2812 LED strips with software bit-banging requires microsecond-accurate timing ($800\text{ kHz}$) and disabling interrupts during transmission, which causes severe timing jitter in flight controllers, communication stacks, and RTOS threads.

**WS2812** solves this by offloading the entire protocol to a **hardware PIO state machine** and **Direct Memory Access (DMA)**:
- Frame data is written into an internal 32-bit DMA buffer.
- `show()` triggers DMA streaming directly to the PIO state machine without blocking the CPU.
- Uses `HighPIO` to ensure multiple LED strip instances share the same PIO program memory space without duplicating instructions.
- Includes a comprehensive palette of predefined RGB color constants (`WS2812Colors`).

---

## Features

- **Non-Blocking DMA Transfers**: CPU is free to calculate flight dynamics or process radio packets while LEDs refresh.
- **Microsecond Precision**: PIO state machine executes at exactly 8.0 MHz (10 clock cycles per 800 kHz bit).
- **Auto-Handled GRB Bit Packing**: Automatically formats red, green, and blue intensities into the high-order bits required by the 24-bit PIO shifter.
- **Multiple Strips Support**: Drive multiple independent LED strips on different GPIO pins using separate state machines.
- **Rich Color Library**: Predefined colors (`RED`, `GREEN`, `BLUE`, `GOLD`, `ORANGE`, `TEAL`, `PURPLE`, etc.).

---

## Hardware & Wiring

```text
Raspberry Pi Pico               WS2812 / NeoPixel Strip
-----------------               -----------------------
5V (VBUS, Pin 40)*  --------->  5V / VDD
GND (Pin 38)        --------->  GND
GPIO 16             --------->  DIN (Data In)
```

> [!TIP]
> - While WS2812 LEDs generally accept 3.3V logic signals from the Pico when powered at 5V, using a logic level shifter or powering the strip at $\approx 4.5\text{V}$ (or placing a diode in series with the 5V line) ensures optimal noise margin.
> - For long strips, add a $1000\ \mu\text{F}$ capacitor across $+5\text{V}$ and $\text{GND}$, and place a $330\ \Omega - 470\ \Omega$ series resistor on the data line.

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(WS2812)

target_link_libraries(${PROJECT_NAME} PRIVATE
    WS2812
    HighPIO
    pico_stdlib
    hardware_pio
    hardware_dma
    hardware_clocks
)
```

---

## API Reference

### Color Types & Palette

```cpp
struct RGB
{
    uint8_t r; ///< Red channel (0-255)
    uint8_t g; ///< Green channel (0-255)
    uint8_t b; ///< Blue channel (0-255)
};

namespace WS2812Colors
{
    constexpr WS2812::RGB BLACK, WHITE, SILVER, GRAY;
    constexpr WS2812::RGB RED, GREEN, BLUE, YELLOW, CYAN, MAGENTA, ORANGE, PINK, BROWN, GOLD;
    constexpr WS2812::RGB MAROON, OLIVE, DARK_GREEN, TEAL, NAVY, PURPLE;
}
```

### Constructor & Destructor

```cpp
WS2812(PIO pio, uint sm, uint pin, uint num_leds, int dma_chan = -1);
~WS2812();
```
- `pio`: PIO block (`pio0` or `pio1`).
- `sm`: State machine index ($0-3$).
- `pin`: GPIO output pin number.
- `num_leds`: Total number of pixels in the strip.
- `dma_chan`: DMA channel (pass `-1` to auto-claim an unused channel).

### Methods

```cpp
void init();
```
Loads the PIO microcode (cached via `HighPIO`), configures the 8 MHz clock divider, sets up DMA channel pacing, and clears the pixel buffer.

```cpp
void show();
```
Triggers non-blocking DMA transmission of the buffer to the LED strip.

```cpp
void set_pixel_color(uint index, uint8_t r, uint8_t g, uint8_t b);
void set_pixel_color(uint index, RGB color);
```
Updates the RGB color of pixel `index` ($0$-based) in memory.

```cpp
void clear();
```
Sets all pixel entries in the buffer to black (`0, 0, 0`). Call `show()` to send the blank state to the strip.

---

## Example Usage

```cpp
#include "pico/stdlib.h"
#include "WS2812.h"

using namespace WS2812Colors;

int main()
{
    stdio_init_all();

    const uint DATA_PIN = 16;
    const uint NUM_LEDS = 8;

    // Create WS2812 controller on pio1, state machine 0
    WS2812 strip(pio1, 0, DATA_PIN, NUM_LEDS);
    strip.init();

    WS2812::RGB colors[] = {RED, ORANGE, YELLOW, GREEN, CYAN, BLUE, PURPLE, WHITE};

    while (true)
    {
        // Chase effect
        for (uint offset = 0; offset < NUM_LEDS; offset++)
        {
            for (uint i = 0; i < NUM_LEDS; i++)
            {
                strip.set_pixel_color(i, colors[(i + offset) % 8]);
            }
            strip.show();
            sleep_ms(150);
        }
    }

    return 0;
}
```
