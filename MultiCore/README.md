# MultiCore

C++ RAII (Resource Acquisition Is Initialization) lock guards for Raspberry Pi Pico (RP2040 / RP2350) SDK mutexes.

---

## Overview

The Raspberry Pi Pico C SDK provides hardware spinlocks and software mutexes (`mutex_t`, `recursive_mutex_t`) to coordinate tasks across both dual-core ARM Cortex-M processors. However, manual management (`mutex_enter_blocking` / `mutex_exit`) is error-prone: if a function returns early, encounters a break, or throws an error before calling `mutex_exit()`, a permanent deadlock occurs.

**MultiCore** provides modern C++ RAII scope guards:
- Automatically enters/locks the mutex upon construction.
- Automatically exits/unlocks the mutex when leaving scope (function return, block exit, `break`, or exception).

---

## Features

- **Zero Runtime Overhead**: Inline constructor/destructor wrappers around Pico SDK mutex APIs.
- **Deadlock Prevention**: Guarantees mutex release on any early exit path.
- **Support for Both Mutex Types**:
  - `ScopedMutex`: Guard for standard `mutex_t`.
  - `ScopedMutexRecursive`: Guard for recursive `recursive_mutex_t` (allows the same core to acquire the lock multiple times without deadlocking).

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(MultiCore)

target_link_libraries(${PROJECT_NAME} PRIVATE
    MultiCore
    pico_stdlib
    pico_multicore
)
```

---

## API Reference

```cpp
#include "MultiCore.h"
```

### `ScopedMutex`

Guard for `mutex_t`:

```cpp
struct ScopedMutex
{
    mutex_t *m;
    ScopedMutex(mutex_t *mut); // Calls mutex_enter_blocking(m)
    ~ScopedMutex();            // Calls mutex_exit(m)
};
```

### `ScopedMutexRecursive`

Guard for `recursive_mutex_t`:

```cpp
struct ScopedMutexRecursive
{
    recursive_mutex_t *m;
    ScopedMutexRecursive(recursive_mutex_t *mut); // Calls recursive_mutex_enter_blocking(m)
    ~ScopedMutexRecursive();                      // Calls recursive_mutex_exit(m)
};
```

---

## Example Usage

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/mutex.h"
#include "MultiCore.h"

// Define global mutexes
auto_init_mutex(data_mutex);
auto_init_recursive_mutex(rec_mutex);

int shared_counter = 0;

void increment_counter()
{
    // Automatically locks data_mutex here
    ScopedMutex lock(&data_mutex);

    shared_counter++;

    if (shared_counter >= 1000)
    {
        return; // Safely unlocks data_mutex on early return!
    }

    // Automatically unlocks data_mutex when leaving function scope
}

void core1_worker()
{
    while (true)
    {
        increment_counter();
        sleep_ms(1);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    multicore_launch_core1(core1_worker);

    while (true)
    {
        {
            ScopedMutex lock(&data_mutex);
            printf("Counter: %d\n", shared_counter);
        }
        sleep_ms(500);
    }
}
```
