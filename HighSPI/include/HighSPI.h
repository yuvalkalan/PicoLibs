#pragma once
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/sync.h"
#include "hardware/gpio.h"

#ifndef NUM_SPIS
#define NUM_SPIS 2
#endif

#ifndef HIGHSPI_PIN_UNUSED
#define HIGHSPI_PIN_UNUSED ((uint) - 1)
#endif

/**
 * @brief Reusable high-level SPI hardware wrapper class.
 *
 * Provides CSn assertion/deassertion, single byte strobes, single byte and burst
 * read/write transactions, and SPI peripheral initialization on the RP2040/RP2350.
 * Automatically tracks bus initialization state to initialize the physical bus
 * only once across multiple device instances.
 */
class HighSPI
{
public:
    static constexpr uint PIN_UNUSED = HIGHSPI_PIN_UNUSED;

private:
    static bool s_bus_initialized[NUM_SPIS];

protected:
    spi_inst_t *m_spi;                 ///< Pointer to hardware SPI peripheral instance (spi0 or spi1)
    uint m_baudrate;                   ///< SPI clock frequency in Hz
    uint m_miso, m_csn, m_sck, m_mosi; ///< GPIO pin assignments for SPI bus

protected:
    /**
     * @brief Transmits a single command byte while asserting CSn and returns the received byte.
     * @param cmd Command strobe byte.
     * @return Byte returned from slave during strobe transmission.
     */
    uint8_t strobe(uint8_t cmd);

    /**
     * @brief Writes a single byte to an address or register over SPI.
     * @param address Target address / register byte.
     * @param data Data byte to write.
     */
    void write_single_byte(uint8_t address, const uint8_t data);

    /**
     * @brief Reads a single byte from an address or register over SPI.
     * @param address Target address / register byte.
     * @return Byte read from slave device.
     */
    uint8_t read_single_byte(uint8_t address);

    /**
     * @brief Writes a buffer of bytes starting at a specified register/command address.
     * @param address Target starting address byte.
     * @param buffer Pointer to source data buffer.
     * @param bytes Number of bytes to transmit.
     */
    void write_burst(uint8_t address, const uint8_t *buffer, size_t bytes);

    /**
     * @brief Reads a buffer of bytes starting at a specified register/command address.
     * @param address Target starting address byte.
     * @param buffer Destination buffer array.
     * @param bytes Number of bytes to read.
     */
    void read_burst(uint8_t address, uint8_t *buffer, uint8_t bytes);

public:
    /**
     * @brief Initializes SPI peripheral, sets pin GPIO functions for MISO/MOSI/SCK (if assigned),
     *        configures CSn as GPIO output and sets it to deasserted (high) if assigned.
     *        Only initializes the shared SPI bus once; subsequent calls only configure this instance's CSn pin unless force is true.
     * @param force If true, forces re-initialization of the shared SPI bus even if already initialized.
     */
    void init_spi(bool force = false);

    /**
     * @brief Checks if the given hardware SPI bus has already been initialized.
     * @param spi Pointer to hardware SPI instance (spi0 or spi1).
     * @return true if the bus has been initialized, false otherwise.
     */
    static bool is_bus_initialized(spi_inst_t *spi);

    /**
     * @brief Resets the initialization tracking state for the specified SPI bus.
     * @param spi Pointer to hardware SPI instance (spi0 or spi1).
     */
    static void reset_bus_state(spi_inst_t *spi);

protected: // helper functions (use as macros)
    /** @brief Asserts Chip Select pin low (active) if assigned. */
    __always_inline void select()
    {
        if (m_csn != HIGHSPI_PIN_UNUSED)
            gpio_put(m_csn, 0);
    }
    /** @brief Deasserts Chip Select pin high (inactive) if assigned. */
    __always_inline void deselect()
    {
        if (m_csn != HIGHSPI_PIN_UNUSED)
            gpio_put(m_csn, 1);
    }

public:
    /**
     * @brief Constructs a HighSPI wrapper instance with all pin assignments.
     * @param spi Hardware SPI peripheral instance (spi0 or spi1).
     * @param miso GPIO pin for MISO / RX (or PIN_UNUSED if not used).
     * @param csn GPIO pin for Chip Select (active-low, or PIN_UNUSED if not used).
     * @param sck GPIO pin for SPI Clock.
     * @param mosi GPIO pin for MOSI / TX.
     * @param baudrate SPI clock frequency in Hz (e.g. 10000000 for 10MHz).
     */
    HighSPI(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint baudrate);

    /**
     * @brief Constructs a HighSPI wrapper instance for transmit-only SPI without CS or MISO.
     * @param spi Hardware SPI peripheral instance (spi0 or spi1).
     * @param sck GPIO pin for SPI Clock.
     * @param mosi GPIO pin for MOSI / TX.
     * @param baudrate SPI clock frequency in Hz.
     */
    HighSPI(spi_inst_t *spi, uint sck, uint mosi, uint baudrate);
};
