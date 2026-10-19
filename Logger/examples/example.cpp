#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "Logger.h"

// Core 1 thread generating background telemetry logs
void core1_worker()
{
    int core1_pings = 0;
    while (true)
    {
        Logger::print(LogLevel::DEBUG, "Core 1 telemetry task heartbeat #%d\n", core1_pings++);
        sleep_ms(1500);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    // Set filter threshold to TRACE to display all log messages
    Logger::set_level(LogLevel::TRACE);

    Logger::print(LogLevel::INFO, "=== PicoLibs Logger Diagnostic Demo ===\n");

    // Launch Core 1 task to show concurrent thread-safe logging without interleaved text
    multicore_launch_core1(core1_worker);

    Logger::print(LogLevel::TRACE, "Tracing register read at SPI address 0x1F\n");
    Logger::print(LogLevel::DEBUG, "Connecting to peripheral via I2C at 400kHz\n");
    Logger::print(LogLevel::INFO, "System online and calibrated. Battery level: 98%%\n");
    Logger::print(LogLevel::WEAK_WARNING, "Packet checksum retried (attempt 1/5)\n");
    Logger::print(LogLevel::WARNING, "Barometer altitude drift detected: +1.2m\n");
    Logger::print(LogLevel::ERROR, "Radio ACK timeout on channel 76 after 20 retries\n");
    Logger::print(LogLevel::CRITICAL, "Emergency failsafe triggered: Motors disarmed\n");

    sleep_ms(3000);

    // Increase filter threshold to INFO (hides TRACE and DEBUG)
    Logger::print(LogLevel::INFO, "Changing log filter level to INFO (suppressing TRACE/DEBUG)...\n");
    Logger::set_level(LogLevel::INFO);

    Logger::print(LogLevel::TRACE, "This TRACE message will be suppressed.\n");
    Logger::print(LogLevel::DEBUG, "This DEBUG message will be suppressed.\n");
    Logger::print(LogLevel::INFO, "This INFO message will still be shown.\n");

    while (true)
    {
        sleep_ms(1000);
    }

    return 0;
}
