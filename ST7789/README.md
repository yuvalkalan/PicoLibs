# ST7789 Display Library for PicoLibs

A high-performance C++ driver for ST7789 TFT LCD displays on the Raspberry Pi Pico (RP2040 / RP2350), built directly on top of the `HighSPI` hardware wrapper.

## Key Features

- **No CS or MISO by Default**: Designed specifically for the most prevalent ST7789 breakout modules (such as 1.3", 1.54", and 2.0" panels) which break out only SCL, SDA, DC, RES, and BLK pins. CS and MISO are completely optional and default to `PIN_UNUSED`.
- **HighSPI Integration**: Inherits from and utilizes `HighSPI` for shared SPI bus initialization, configuration, and transactions.
- **DMA Acceleration**: Pixel streams are transmitted directly from RAM to the SPI TX FIFO using RP2040 DMA channels, freeing the CPU during transfers.
- **RAM Framebuffer**: All graphics operations (`draw_pixel`, `draw_line`, `fill_rect`, `draw_string`, etc.) operate purely in an internal RAM buffer. The physical display is only updated when `update()` is called.
- **Dirty-Rectangle Updates**: Automatically tracks the minimal bounding box of modified pixels. Calling `update()` transmits only the bounding box of changed content rather than the entire screen, drastically reducing SPI bus utilization and maximizing framerate.
- **Non-Blocking & Overlap Protection**: `update()` initiates an asynchronous DMA transfer. If `update()` is invoked while a previous DMA transmission is still active, the call is safely ignored without stalling or corrupting the display.

---

## Pinout & Wiring

Typical ST7789 modules require only 4 or 5 GPIOs:

| ST7789 Module Pin | RP2040 GPIO (Example) | Description |
|-------------------|-----------------------|-------------|
| **VCC**           | 3.3V (Pin 36)         | Power supply (3.3V) |
| **GND**           | GND (Pin 38)          | Ground |
| **SCL**           | GPIO 18               | SPI Clock (SCK) |
| **SDA**           | GPIO 19               | SPI MOSI (TX) |
| **RES** (RST)     | GPIO 21 (optional)    | Hardware Reset (or 3.3V) |
| **DC**            | GPIO 20               | Data / Command selection |
| **BLK**           | GPIO 22 (optional)    | Backlight control (or 3.3V) |
| **CS**            | *Not Connected*       | CS is tied to GND on module (default) |
| **MISO**          | *Not Connected*       | ST7789 is write-only (default) |

---

## Quick Start

```cpp
#include "pico/stdlib.h"
#include "ST7789.h"

using namespace ST7789Colors;

int main()
{
    stdio_init_all();

    // Default constructor: No CS or MISO required!
    // ST7789(spi, sck, mosi, dc, rst, bl, width, height)
    ST7789 display(spi0, 18, 19, 20, 21, 22, 240, 240);

    // Initialize SPI, DMA, and display controller
    display.init();

    // Clear buffer (drawing operations only update RAM)
    display.clear(BLACK);

    // Draw UI elements
    display.fill_rect(20, 20, 100, 50, RED);
    display.draw_string(25, 35, "Hello Pico!", WHITE, RED, 1);

    // Push dirty region to physical display via DMA
    display.update();

    // Main animation loop
    int x = 20;
    while (true)
    {
        // Erase old position
        display.fill_rect(x, 100, 20, 20, BLACK);

        x = (x + 2) % 220;

        // Draw new position
        display.fill_rect(x, 100, 20, 20, GREEN);

        // Non-blocking update: transmits ONLY the changed area!
        // If previous DMA transfer is still active, this call is safely ignored.
        display.update();

        sleep_ms(16);
    }
}
```

---

## API Summary

### Constructors
- `ST7789(spi, sck, mosi, dc, rst = PIN_UNUSED, bl = PIN_UNUSED, width = 240, height = 240, baudrate = 62'500'000, dma_chan = -1)`
  *Default constructor without CS or MISO pins.*
- `ST7789(spi, sck, mosi, dc, rst, bl, csn, miso, width, height, baudrate, dma_chan)`
  *Overloaded constructor for boards with CS and MISO broken out.*
- `ST7789(const Config &config)`
  *Configuration struct based initialization.*

### Display Control
- `void init()`: Configures SPI, GPIOs, DMA channel, and sends initialization commands.
- `void reset()`: Performs hardware reset pulse (or software reset fallback).
- `void set_rotation(uint8_t rot)`: Sets orientation (`0`: 0°, `1`: 90°, `2`: 180°, `3`: 270°).
- `void set_offset(uint16_t col, uint16_t row)`: Customizes column and row offsets for atypical panels.
- `void set_inversion(bool invert)`: Sets display color inversion (enabled by default for IPS panels).
- `void set_backlight(bool on)`: Controls backlight GPIO.
- `void sleep(bool enable)`: Puts display into low-power sleep mode or wakes it up.

### Framebuffer & DMA Updates
- `void update()`: Starts non-blocking DMA transfer of the dirty rectangle. Ignored if busy.
- `bool is_busy()`: Returns `true` if a DMA transfer is actively in progress.
- `void wait_for_update()`: Blocks until the current DMA transfer completes.
- `void invalidate()`: Forces the entire screen to be treated as dirty on next update.
- `void invalidate_rect(x, y, w, h)`: Manually marks a sub-region as dirty.
- `uint16_t *get_buffer()`: Direct access to the internal 16-bit RGB565 framebuffer.

### Drawing Primitives (RAM Buffer Only)
- `clear(color)` / `fill(color)`
- `draw_pixel(x, y, color)` / `get_pixel(x, y)`
- `draw_line(x0, y0, x1, y1, color)`
- `draw_fast_h_line(x, y, w, color)`
- `draw_fast_v_line(x, y, h, color)`
- `draw_rect(x, y, w, h, color)` / `fill_rect(x, y, w, h, color)`
- `draw_circle(x0, y0, r, color)` / `fill_circle(x0, y0, r, color)`
- `draw_char(x, y, c, color, bg, size)`
- `draw_string(x, y, str, color, bg, size)`
- `draw_bitmap(x, y, bitmap, w, h, color)`: 1-bit monochrome bitmap (transparent background, Arduino Adafruit-GFX style)
- `draw_bitmap(x, y, bitmap, w, h, color, bg)`: 1-bit monochrome bitmap with background color
- `draw_bitmap(x, y, bitmap, mask, w, h, color)`: 1-bit monochrome bitmap with transparency mask
- `draw_rgb_bitmap(x, y, bitmap, w, h)`: 16-bit RGB565 full-color bitmap
- `draw_rgb_bitmap(x, y, bitmap, mask, w, h)`: 16-bit RGB565 full-color bitmap with 1-bit mask
