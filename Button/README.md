# Button

Interrupt-driven, non-blocking GPIO button driver with hardware alarm debouncing and gesture detection (`CLICK`, `DOUBLE_CLICK`, and `LONG_PRESS`) for the Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **Button** library provides zero-polling, background button gesture detection using RP2040/RP2350 GPIO edge interrupts (`IO_IRQ_BANK0`) paired with Pico SDK hardware alarms (`pico/time.h`).

When a button is idle, it consumes **zero CPU cycles** and **zero timer alarms**. On a physical edge transition, an interrupt triggers a hardware debounce window, tracks hold duration for long-press detection (over 1 second by default), and disambiguates single vs. double clicks—depositing confirmed events into a thread-safe, multicore-safe FIFO mailbox queue.

Designed out-of-the-box for tactile switches and analog joystick integrated buttons such as the **K-SILVER JS16 PRO TMR** thumbstick L3/R3 switches (`ADS1115_M::LEFT_BUTTON` and `ADS1115_M::RIGHT_BUTTON`).

---

## Features

- **Interrupt-Driven Background Engine**: Uses `GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE` and one-shot hardware alarms—no polling required in `main()`.
- **Three Gesture Classifications**:
  - `Button::Event::CLICK`: Single short press and release.
  - `Button::Event::DOUBLE_CLICK`: Two presses within the configurable double-click window (`300 ms` default).
  - `Button::Event::LONG_PRESS`: Continuous hold exceeding the long-press threshold (`1000 ms` / 1 second default), emitted immediately once the threshold is crossed without waiting for release.
- **Bounce & Glitch Immunity**: Contact bounce is filtered using Schmitt trigger hysteresis and a settling timer (`25 ms` default) that reuses a single alarm slot per button.
- **Non-Blocking Event Mailbox**: `get_event()`, `peek_event()`, and `has_event()` read from a 16-entry FIFO ring buffer protected by `critical_section_t` (safe across Core 0, Core 1, and ISRs).
- **Configurable Polarity & Pulls**: Defaults to active-low with internal pull-up enabled (standard momentary switch wired to GND), configurable per instance.

---

## Gesture State Machine

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> FIRST_PRESS : Debounced Press
    FIRST_PRESS --> LONG_PRESS_EMITTED : Held >= 1000 ms\n[Enqueue LONG_PRESS]
    LONG_PRESS_EMITTED --> IDLE : Debounced Release
    FIRST_PRESS --> WAIT_DOUBLE_CLICK : Debounced Release (< 1000 ms)
    WAIT_DOUBLE_CLICK --> IDLE : Window Expired (300 ms)\n[Enqueue CLICK]
    WAIT_DOUBLE_CLICK --> DOUBLE_CLICK_EMITTED : 2nd Debounced Press (< 300 ms)\n[Enqueue DOUBLE_CLICK]
    DOUBLE_CLICK_EMITTED --> IDLE : Debounced Release
```

---

## CMake Integration

Add `Button` to your `CMakeLists.txt`:

```cmake
add_subdirectory(Button)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Button
    pico_stdlib
)
```

---

## API Reference

### Event Enum

```cpp
enum class Button::Event : uint8_t
{
    NONE = 0,     // No event pending in the queue
    CLICK,        // Single short press and release
    DOUBLE_CLICK, // Two presses within double_click_ms window
    LONG_PRESS    // Held continuously for >= long_press_ms (default 1000 ms)
};
```

### Constructor

```cpp
Button(uint pin,
       bool active_low = true,
       bool enable_pull = true,
       uint32_t debounce_ms = Button::DEFAULT_DEBOUNCE_MS,         // 25 ms
       uint32_t double_click_ms = Button::DEFAULT_DOUBLE_CLICK_MS, // 300 ms
       uint32_t long_press_ms = Button::DEFAULT_LONG_PRESS_MS);    // 1000 ms
```

### Methods

| Method | Description |
| :--- | :--- |
| `void init()` | Initializes GPIO pin, internal pull resistor, hysteresis, and edge IRQ (called automatically by constructor). |
| `Event get_event()` | Pops and returns the oldest pending `Button::Event`, or `Event::NONE` if the queue is empty. |
| `Event peek_event() const` | Returns the oldest pending `Button::Event` without removing it from the queue. |
| `bool has_event() const` | Returns `true` if at least one event is queued in the mailbox. |
| `void clear_events()` | Clears all queued events. |
| `bool is_pressed() const` | Returns the current debounced logical state (`true` when pressed). |
| `bool read_raw() const` | Returns the instantaneous un-debounced hardware pin state. |
| `uint get_pin() const` | Returns the configured GPIO pin number. |
| `void set_debounce_time(uint32_t ms)` | Updates the contact debounce duration in milliseconds. |
| `void set_double_click_time(uint32_t ms)` | Updates the double-click window in milliseconds (`0` disables double-click wait). |
| `void set_long_press_time(uint32_t ms)` | Updates the long-press hold threshold in milliseconds. |
| `static const char* event_to_string(Event)` | Converts an `Event` enum into `"NONE"`, `"CLICK"`, `"DOUBLE_CLICK"`, or `"LONG_PRESS"`. |

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "Button.h"

constexpr uint LEFT_BUTTON  = 15; // ADS1115_M::LEFT_BUTTON
constexpr uint RIGHT_BUTTON = 16; // ADS1115_M::RIGHT_BUTTON

int main()
{
    stdio_init_all();

    Button left_btn(LEFT_BUTTON);
    Button right_btn(RIGHT_BUTTON);

    while (true)
    {
        switch (left_btn.get_event())
        {
        case Button::Event::CLICK:
            printf("Left Button: Single Click\n");
            break;
        case Button::Event::DOUBLE_CLICK:
            printf("Left Button: Double Click\n");
            break;
        case Button::Event::LONG_PRESS:
            printf("Left Button: Long Press (>1s)\n");
            break;
        default:
            break;
        }

        switch (right_btn.get_event())
        {
        case Button::Event::CLICK:
            printf("Right Button: Single Click\n");
            break;
        case Button::Event::DOUBLE_CLICK:
            printf("Right Button: Double Click\n");
            break;
        case Button::Event::LONG_PRESS:
            printf("Right Button: Long Press (>1s)\n");
            break;
        default:
            break;
        }

        sleep_ms(10);
    }
}
```
