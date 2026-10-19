#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

#include "hardware/rtc.h"
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/irq.h"

/**
 * @brief Structured GPS fix data decoded from NMEA sentence streams.
 */
struct __attribute__((packed)) GPSData
{
    int32_t latitude;   ///< Latitude scaled by 1e7 (decimal degrees = latitude / 1e7)
    int32_t longitude;  ///< Longitude scaled by 1e7 (decimal degrees = longitude / 1e7)

    uint32_t year : 6;   ///< Year offset from 2000 (0-63)
    uint32_t month : 4;  ///< Month (1-12)
    uint32_t day : 5;    ///< Day of month (1-31)
    uint32_t hour : 5;   ///< UTC hour (0-23)
    uint32_t minute : 6; ///< UTC minute (0-59)
    uint32_t second : 6; ///< UTC second (0-59)

    int16_t altitude_m;  ///< Altitude in meters above mean sea level
    uint16_t speed_kmh;  ///< Speed over ground in km/h * 100
    uint16_t heading_deg;///< Course over ground in degrees * 100

    uint8_t satellites;  ///< Number of active GPS satellites in fix
    bool valid;          ///< Fix validity flag (true if fix is active)
};

/**
 * @brief Interrupt-driven driver for u-blox NEO-6M GPS modules over UART.
 * 
 * Uses hardware UART RX interrupts and double-buffered "mailboxes" for $GPRMC
 * and $GPGGA sentences to parse position, altitude, speed, satellites, and UTC time
 * without dropping characters.
 */
class NEO6
{
private:
    uart_inst_t *m_uart;
    uint m_baudrate;
    uint m_tx;
    uint m_rx;
    GPSData m_data;

    static NEO6 *s_instance;
    static void on_uart_rx_isr();
    void isr_handler();

    // --- ISR Temporary Buffer ---
    char m_isr_buffer[128];
    int m_isr_index;

    // --- Mailbox Buffers ---
    volatile char m_latest_rmc[128];
    volatile char m_latest_gga[128];
    volatile bool m_rmc_ready;
    volatile bool m_gga_ready;

    // Main loop parser buffer
    char m_buffer[128];

public:
    /** @brief Returns speed over ground in kilometers per hour (km/h). */
    float get_speed_kmh() const;
    /** @brief Returns number of tracked satellites. */
    uint8_t get_sat_counter() const;
    /** @brief Returns altitude in meters above sea level. */
    int16_t get_altitude() const;
    /** @brief Returns latitude in decimal degrees (+ North, - South). */
    double get_latitude() const;
    /** @brief Returns longitude in decimal degrees (+ East, - West). */
    double get_longitude() const;
    /** @brief Checks if GPS module currently has a valid positional fix. */
    bool is_valid() const;
    /** @brief Returns course heading in degrees (0.0 to 359.9). */
    float get_direction() const;
    /** @brief Returns UTC date and time populated in a Pico SDK datetime_t struct. */
    datetime_t get_datetime() const;
    /** @brief Returns pointer to the internal raw GPSData structure. */
    const GPSData *get_raw_value() const;

public:
    /**
     * @brief Checks mailbox buffers for completed NMEA lines, parses them, and updates GPSData.
     * @return true if new GPS data was parsed, false otherwise.
     */
    bool update();

public:
    /**
     * @brief Constructs a NEO-6M GPS driver instance and sets up UART RX interrupt.
     * @param uart Hardware UART port (uart0 or uart1).
     * @param baudrate Serial baud rate (typically 9600 for standard NEO-6M).
     * @param tx GPIO pin for Pico UART TX.
     * @param rx GPIO pin for Pico UART RX.
     */
    NEO6(uart_inst_t *uart, uint baudrate, uint tx, uint rx);

    /**
     * @brief Destructs NEO6 instance, disables UART interrupts and clears instance pointer.
     */
    ~NEO6();
};