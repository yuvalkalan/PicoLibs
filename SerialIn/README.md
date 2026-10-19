# SerialIn

USB CDC serial input monitor and developer hotkey utility (quick BOOTSEL jump & watchdog reboot) for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

When developing and flashing firmware onto the Raspberry Pi Pico over USB, pressing the physical white `BOOTSEL` button while replugging the USB cable is tedious and causes physical wear on the USB connector.

**SerialIn** solves this by monitoring the USB CDC serial stream in the background using TinyUSB (`tusb.h`):
- **Pressing `Ctrl+C` in your terminal** immediately reboots the Pico into **BOOTSEL mass-storage mode**, ready to receive a new `.uf2` binary.
- **Pressing `Ctrl+D`** triggers an immediate hardware watchdog reboot.
- **`wait_for_serial()`** pauses program boot until a terminal client (Minicom, VS Code, PuTTY) connects, ensuring initialization prints are not lost.

---

## Developer Hotkeys

| Hotkey | ASCII Code | Action Triggered |
| :---: | :---: | :--- |
| **Ctrl + C** | `0x03` | Jumps to ROM BOOTSEL flashing mode (`reset_usb_boot(0, 0)`) |
| **Ctrl + D** | `0x04` | Triggers immediate hardware watchdog reset (`watchdog_enable(0, 0)`) |

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(SerialIn)

target_link_libraries(${PROJECT_NAME} PRIVATE
    SerialIn
    pico_stdlib
    pico_bootrom
    hardware_watchdog
    pico_stdio_usb
)
```

Make sure USB stdio is enabled in your root `CMakeLists.txt`:
```cmake
pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)
```

---

## API Reference

### Constructor

```cpp
SerialIn();
```
Constructs a serial monitor instance.

### Methods

```cpp
void update();
```
Processes TinyUSB tasks (`tud_task()`), reads pending characters from the CDC FIFO, checks for developer hotkeys (`Ctrl+C`, `Ctrl+D`), and consumes incoming input.

### Free Functions

```cpp
void serial_core();
```
Infinite loop runner (`while(true) serial_in.update();`). Convenient for running on Core 1:
```cpp
multicore_launch_core1(serial_core);
```

```cpp
void wait_for_serial(int timeout_ms);
```
Blocks execution until the USB host opens the COM port (or until `timeout_ms` expires).

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "SerialIn.h"

int main()
{
    stdio_init_all();

    // Wait up to 5 seconds for serial terminal to connect before continuing
    wait_for_serial(5000);

    // Launch SerialIn monitor on Core 1
    multicore_launch_core1(serial_core);

    printf("Pico online! Press Ctrl+C in terminal anytime to jump to BOOTSEL mode.\n");
    printf("Press Ctrl+D to reboot the board.\n");

    int counter = 0;
    while (true)
    {
        printf("Application loop tick: %d\n", counter++);
        sleep_ms(1000);
    }
}
```
