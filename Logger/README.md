# Logger

Thread-safe, colorized diagnostic logging framework with millisecond timestamps for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

When running multithreaded applications across both ARM Cortex-M cores on the RP2040/RP2350, standard `printf()` calls frequently interleave, garble serial output, or cause race conditions.

**Logger** provides:
- **Multicore Thread Safety**: Synchronizes all terminal output using RAII `ScopedMutex` locking.
- **Millisecond Timestamps**: Automatically prepends `[<ms>]` elapsed time since boot to every log entry.
- **ANSI Terminal Colors**: Color-coded severity tags for clear visualization in serial monitors (VS Code, Minicom, PuTTY, TeraTerm).
- **Runtime Severity Filtering**: Ignores log calls below the active severity threshold with minimal overhead.
- **Build-Aware Defaults**: Defaults to `TRACE` level in Debug builds (`#ifndef NDEBUG`) and `INFO` level in Release builds.

---

## Severity Levels & Color Schemes

| Log Level | Enum Value | ANSI Color | Typical Usage |
| :--- | :--- | :--- | :--- |
| **TRACE** | `LogLevel::TRACE` | Gray | High-frequency packet dumps, loop timing |
| **DEBUG** | `LogLevel::DEBUG` | Cyan | State transitions, handshake stages |
| **WEAK_WARNING** | `LogLevel::WEAK_WARNING` | Magenta | Retried transmissions, temporary drops |
| **INFO** | `LogLevel::INFO` | Green | Milestone events, successful connections |
| **WARNING** | `LogLevel::WARNING` | Yellow | Checksum mismatches, recoverable errors |
| **ERROR** | `LogLevel::ERROR` | Red | Communication timeouts, dropped links |
| **CRITICAL** | `LogLevel::CRITICAL` | Bold Red | Hardware initialization failures, panics |

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(Logger)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Logger
    MultiCore
    pico_stdlib
)
```

---

## API Reference

```cpp
#include "Logger.h"
```

### Methods (Static)

```cpp
static void print(LogLevel level, const char *fmt, ...);
```
- Compares `level` with the current active log level. If eligible, acquires the mutex, prints the timestamp, prepends the colored level tag, formats the message with `vprintf()`, resets terminal color attributes (`\033[0m`), and releases the mutex.

```cpp
static void set_level(LogLevel level);
```
- Sets the global filter threshold. Messages with severity strictly less than `level` will be discarded immediately.

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "Logger.h"

void core1_worker()
{
    while (true)
    {
        Logger::print(LogLevel::DEBUG, "Core 1 heartbeat ping\n");
        sleep_ms(2000);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    // Filter out TRACE logs, display DEBUG and higher
    Logger::set_level(LogLevel::DEBUG);

    Logger::print(LogLevel::INFO, "System booting up...\n");

    multicore_launch_core1(core1_worker);

    Logger::print(LogLevel::TRACE, "This message will NOT appear (below threshold)\n");
    Logger::print(LogLevel::DEBUG, "Sensors initialized successfully\n");
    Logger::print(LogLevel::WARNING, "Battery voltage below 3.6V: %.2fV\n", 3.52f);
    Logger::print(LogLevel::ERROR, "Radio ACK timeout on channel %d\n", 5);

    while (true)
    {
        tight_loop_contents();
    }
}
```
