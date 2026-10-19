#pragma once
#include <stdio.h>
#include <stdarg.h>
#include "pico/stdlib.h"
#include "MultiCore.h"

/**
 * @brief Log severity levels for filtered terminal output.
 */
enum class LogLevel
{
    TRACE = 0,    ///< Verbose protocol traces and microsecond timing details
    DEBUG,        ///< Debugging diagnostics and handshake steps
    WEAK_WARNING, ///< Soft non-fatal warnings or dropped packets
    INFO,         ///< General informational status messages
    WARNING,      ///< Recoverable warnings, bad packets, retransmissions
    ERROR,        ///< Errors, buffer overflows, aborted operations
    CRITICAL      ///< Fatal system faults
};

/**
 * @brief Thread-safe ANSI colorized logger with millisecond timestamps.
 * 
 * Protects output using a ScopedMutex lock to ensure messages from multicore
 * tasks do not interleave or corrupt stdio output.
 */
class Logger
{
private:
    Logger() = delete;
    static LogLevel m_level;

public:
    /**
     * @brief Formats and prints a log message if its level meets or exceeds the active threshold.
     * @param level Severity level of this log entry.
     * @param fmt Printf-style format string.
     * @param ... Variable arguments matching the format string.
     */
    static void print(LogLevel level, const char *fmt, ...);

    /**
     * @brief Sets the global minimum log severity filter level.
     * @param level Minimum severity required for output.
     */
    static void set_level(LogLevel level);
};
