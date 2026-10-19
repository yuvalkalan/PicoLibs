# UniqueID

Hardware board identity and board role differentiation for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

Every Raspberry Pi Pico features a unique 64-bit factory identifier embedded inside its NOR flash chip. **UniqueID** reads this silicon identity, formats and logs it, and provides matching functions to automatically configure hardware roles (e.g. Server vs. Client, Drone 1 vs. Drone 2) using a single, unified firmware binary.

---

## Features

- **Hardware Silicon Identity**: Queries the genuine 64-bit flash serial number (`pico_unique_board_id_t`).
- **Board Role Differentiation**: Flash the exact same compiled binary to multiple boards; each board identifies itself on boot and acts accordingly.
- **Formatted Diagnostic Output**: Formats the 16-hex-digit ID string and logs it via `Logger`.
- **Identity Matching**: Constant-time byte-by-byte comparison against reference IDs.

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(UniqueID)

target_link_libraries(${PROJECT_NAME} PRIVATE
    UniqueID
    Logger
    MultiCore
    pico_stdlib
    pico_unique_id
)
```

---

## API Reference

```cpp
#include "UniqueID.h"
```

### Functions

```cpp
void print_id();
```
Fetches the 64-bit unique board ID, converts it into an uppercase hexadecimal string, and logs it using `Logger::print(LogLevel::INFO, "Unique ID: 0x%s\n", ...)`.

```cpp
bool check_id(pico_unique_board_id_t *id);
```
Reads the local board's unique ID and compares all 8 bytes (`PICO_UNIQUE_BOARD_ID_SIZE_BYTES`) against `id`. Returns `true` if identical, `false` otherwise.

---

## Example Usage: Dynamic Board Roles

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "UniqueID.h"
#include "Logger.h"

// Reference IDs discovered using print_id()
pico_unique_board_id_t SERVER_BOARD_ID = {{0xC4, 0xF3, 0xB0, 0x07, 0xB8, 0xAB, 0xC3, 0xE8}};
pico_unique_board_id_t CLIENT_BOARD_ID = {{0xA2, 0x04, 0xC4, 0x42, 0xD4, 0x33, 0x1A, 0x97}};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    // Print the local board's unique serial number
    print_id();

    if (check_id(&SERVER_BOARD_ID))
    {
        Logger::print(LogLevel::INFO, "Detected SERVER board! Starting radio listener...\n");
        // Execute server logic
    }
    else if (check_id(&CLIENT_BOARD_ID))
    {
        Logger::print(LogLevel::INFO, "Detected CLIENT board! Connecting to base station...\n");
        // Execute client logic
    }
    else
    {
        Logger::print(LogLevel::WARNING, "Unregistered board hardware ID.\n");
    }

    while (true)
    {
        tight_loop_contents();
    }
}
```
