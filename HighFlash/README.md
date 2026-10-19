# HighFlash

Safe, sector-aligned persistent flash memory allocator and manager for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The RP2040 and RP2350 execute code directly from external QSPI NOR flash via the Execute-In-Place (XIP) cache. Storing persistent configuration data, calibration profiles, or logs in flash requires careful memory management to prevent accidentally corrupting the compiled program binary or neighboring data.

**HighFlash** provides:
- **Automatic Safe Placement**: Inspects the linker symbol `__flash_binary_end` and places persistent storage strictly beyond the compiled binary image.
- **Sector Isolation**: Automatically rounds requested buffer sizes up to the nearest 4096-byte sector (`FLASH_SECTOR_SIZE`). Multiple `HighFlash` instances sequentially allocate distinct sectors so that erasing one buffer never destroys data in another.
- **Interrupt Safety**: Automatically disables and restores interrupts during critical flash erase and page write operations.
- **Automatic Page Padding**: Packages arbitrary data lengths into 256-byte (`FLASH_PAGE_SIZE`) hardware-aligned blocks padded with `0xFF`.
- **Fast Memory-Mapped Reads**: Reads directly from XIP memory (`0x10000000 + offset`) at full hardware bus speeds.

---

## Memory Layout

```text
0x10000000 (XIP_BASE)
┌──────────────────────────────────────┐
│  Compiled Application Binary         │
│  (.text, .rodata, etc.)              │
├──────────────────────────────────────┤
│  __flash_binary_end                  │
├──────────────────────────────────────┤  <-- Rounded up to 4KB sector boundary
│  HighFlash Instance #1 (e.g. 4096 B) │
├──────────────────────────────────────┤
│  HighFlash Instance #2 (e.g. 8192 B) │
├──────────────────────────────────────┤
│  Unused NOR Flash Storage            │
└──────────────────────────────────────┘
0x10200000 (2MB boundary on standard Pico)
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(HighFlash)

target_link_libraries(${PROJECT_NAME} PRIVATE
    HighFlash
    pico_stdlib
    hardware_flash
    hardware_sync
)
```

---

## API Reference

### Constructor

```cpp
HighFlash(size_t requested_size);
```
- `requested_size`: Desired data storage in bytes. The class automatically rounds this up to the nearest multiple of `FLASH_SECTOR_SIZE` (4096 bytes) and reserves the next available flash offset.

### Methods

```cpp
void erase();
```
Erases all flash sectors assigned to this buffer, returning all bytes to `0xFF`. **NOR flash must always be erased before writing new data.**

```cpp
bool write(const uint8_t *data, size_t len, size_t internal_offset = 0);
```
Programs data into flash:
- `data`: Pointer to source byte buffer.
- `len`: Number of bytes to write.
- `internal_offset`: Destination offset within this buffer (must be a multiple of `FLASH_PAGE_SIZE = 256`).
- Returns `true` on success, `false` if operation exceeds allocated capacity or violates page alignment.

```cpp
bool read(uint8_t *out_buffer, size_t len, size_t internal_offset = 0);
```
Reads data directly from the memory-mapped flash buffer.

```cpp
uint32_t get_offset() const;
```
Returns the starting byte offset from the beginning of flash (0).

```cpp
size_t get_size() const;
```
Returns total allocated size in bytes (always a multiple of 4096).

---

## Example Usage

```cpp
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "HighFlash.h"

struct SystemConfig
{
    uint32_t boot_count;
    float pid_kp;
    char device_name[32];
};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    // Reserve flash space for configuration (will round up to 4096 bytes)
    HighFlash flash_storage(sizeof(SystemConfig));

    printf("Allocated Flash Offset: 0x%08X (Size: %zu bytes)\n",
           flash_storage.get_offset(), flash_storage.get_size());

    SystemConfig config;

    // Read stored config
    flash_storage.read((uint8_t *)&config, sizeof(SystemConfig));

    // If uninitialized (first boot), all bytes are 0xFF
    if (config.boot_count == 0xFFFFFFFF)
    {
        printf("First boot detected! Writing default config...\n");
        config.boot_count = 1;
        config.pid_kp = 1.25f;
        strncpy(config.device_name, "PicoDrone-1", sizeof(config.device_name));

        flash_storage.erase();
        flash_storage.write((const uint8_t *)&config, sizeof(SystemConfig));
    }
    else
    {
        config.boot_count++;
        printf("Boot count: %lu | Device: %s | KP: %.2f\n",
               config.boot_count, config.device_name, config.pid_kp);

        // Update boot count in flash
        flash_storage.erase();
        flash_storage.write((const uint8_t *)&config, sizeof(SystemConfig));
    }

    while (true)
    {
        tight_loop_contents();
    }
}
```
