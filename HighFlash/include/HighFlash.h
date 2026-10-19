#pragma once
#include <cstdint>
#include <cstring>
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/sync.h"

/**
 * HighFlash library for managing flash memory operations.
 * NOTE: this library is not finished yet
 */

/**  TODO List:
 * 1.   Protect against Out-of-Physical-Flash
 * 2.   Protect against multicore (should turn off all interrupts on all cores)
 */

// Symbol provided by the Pico SDK linker script
extern char __flash_binary_end;

/**
 * @brief High-level flash memory storage allocator and manager.
 * 
 * Automatically allocates sector-aligned flash memory regions located safely
 * after the compiled program binary (`__flash_binary_end`), providing sector erase
 * and page-buffered programming operations with interrupt safety.
 */
class HighFlash
{
private:
    uint32_t m_offset;
    size_t m_size;

    // Static function to track the global flash offset across all instances
    static uint32_t &get_global_offset();

public:
    /**
     * @brief Constructs a HighFlash buffer, automatically reserving a sector-aligned region.
     * @param requested_size Desired storage capacity in bytes (rounded up to 4096-byte sectors).
     */
    HighFlash(size_t requested_size);

    /**
     * @brief Erases this buffer's allocated flash sectors (sets all bits to 1 / 0xFF).
     *        MUST be called before writing new data over previously written flash!
     */
    void erase();

    /**
     * @brief Writes data into the allocated flash buffer with automatic 256-byte page alignment.
     * @param data Pointer to source data buffer.
     * @param len Number of bytes to write.
     * @param internal_offset Byte offset within this instance's buffer (must be a multiple of FLASH_PAGE_SIZE = 256).
     * @return true if written successfully, false on out-of-bounds or bad alignment.
     */
    bool write(const uint8_t *data, size_t len, size_t internal_offset = 0);

    /**
     * @brief Reads data directly from memory-mapped XIP flash memory.
     * @param out_buffer Destination buffer pointer.
     * @param len Number of bytes to read.
     * @param internal_offset Offset within buffer to read from.
     * @return true if read succeeded, false if range exceeds buffer size.
     */
    bool read(uint8_t *out_buffer, size_t len, size_t internal_offset = 0);

    /**
     * @brief Returns the byte offset of this buffer relative to flash base (0).
     * @return Flash offset in bytes.
     */
    uint32_t get_offset() const;

    /**
     * @brief Returns the total allocated size of this flash region in bytes.
     * @return Allocated capacity in bytes.
     */
    size_t get_size() const;
};