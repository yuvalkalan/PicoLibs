# LedControl

Thread-safe, non-blocking onboard LED activity indicator and status signaling for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **LedControl** library manages the Raspberry Pi Pico's built-in LED (`PICO_DEFAULT_LED_PIN`, typically GPIO 25 on standard Pico). It operates completely asynchronously without using `sleep_ms()` calls, preventing thread blocking or delays in timing-critical loops.

Internal state modifications and timer evaluations are protected by a hardware mutex, making it fully safe to call from interrupts, Core 0, or Core 1.

---

## Features

- **Non-Blocking Operation**: Calculates elapsed intervals using `get_absolute_time()`. Never halts the CPU.
- **Multicore & Thread Safe**: Synchronized with `pico/mutex.h` (`led_mutex`).
- **Dynamic Blink Rates**: Easily switch between slow heartbeat, fast connection progress, or custom alarm intervals.
- **Preset Timing Constants**:
  - `LED_BLINK_SLOW`: 1000 ms interval (idle / standby)
  - `LED_BLINK_FAST`: 500 ms interval (active connection / busy)

---

## Hardware Support

Controls the default board LED:
- **Raspberry Pi Pico**: GPIO 25.
- Compatible with all boards defining `PICO_DEFAULT_LED_PIN`.

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(LedControl)

target_link_libraries(${PROJECT_NAME} PRIVATE
    LedControl
    pico_stdlib
)
```

---

## API Reference

### Constants

```cpp
#define LED_BLINK_SLOW 1000 // 1 second interval
#define LED_BLINK_FAST 500  // 0.5 second interval
```

### Constructor

```cpp
LedControl();
```
Initializes `PICO_DEFAULT_LED_PIN` as an output and sets initial state to off.

### Methods

```cpp
void update();
```
Checks whether the configured blink period has elapsed since the last toggle. If elapsed, inverts the LED state. Call regularly in your main loop or on a secondary core.

```cpp
void set_blink_speed(uint32_t speed_ms);
```
Updates the blink period in milliseconds (thread-safe).

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "LedControl.h"

LedControl led;

// Background worker blinking the LED on Core 1
void core1_worker()
{
    while (true)
    {
        led.update();
        sleep_ms(10);
    }
}

int main()
{
    stdio_init_all();
    multicore_launch_core1(core1_worker);

    printf("Starting system (Slow Blink: 1000ms)...\n");
    led.set_blink_speed(LED_BLINK_SLOW);
    sleep_ms(5000);

    printf("Switching to Fast Blink (200ms)...\n");
    led.set_blink_speed(200);
    sleep_ms(5000);

    printf("Returning to Normal Fast Blink (500ms)...\n");
    led.set_blink_speed(LED_BLINK_FAST);

    while (true)
    {
        tight_loop_contents();
    }
}
```
