#pragma once

#include <tusb.h>
#include <string>
#include "pico/bootrom.h"
#include <stdio.h>
#include <hardware/watchdog.h>

#define CTRL_C 3
#define CTRL_D 4
#define CTRL_X 24
#define CTRL_Z 26

/**
 * @brief USB CDC serial console monitor with hotkey reboot and bootloader jump commands.
 * 
 * Intercepts Ctrl+C (0x03) to jump directly into the RP2040 USB BOOTSEL flashing mode,
 * and Ctrl+D (0x04) to trigger an immediate hardware watchdog reboot.
 */
class SerialIn
{
private:
    std::string m_message;
    void reset_bootsel();
    void reboot();

public:
    /**
     * @brief Polls USB CDC receive buffer, checks for control characters (Ctrl+C, Ctrl+D),
     *        and consumes incoming characters. Call periodically in main loop or core task.
     */
    void update();

    /**
     * @brief Constructs a SerialIn instance.
     */
    SerialIn();
};

/**
 * @brief Infinite loop helper suitable for launching on Core 1 (`multicore_launch_core1(serial_core)`).
 */
void serial_core();

/**
 * @brief Blocks execution until USB CDC serial host connects or timeout expires.
 * @param timeout_ms Maximum time to wait in milliseconds.
 */
void wait_for_serial(int timeout_ms);