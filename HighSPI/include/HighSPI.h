#pragma once
#include "pico/stdlib.h"
#include "hardware/spi.h"

/**
 * @brief Reusable high-level SPI hardware wrapper class.
 * 
 * Provides CSn assertion/deassertion, single byte strobes, single byte and burst
 * read/write transactions, and SPI peripheral initialization on the RP2040/RP2350.
 */
class HighSPI
{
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

    /**
     * @brief Initializes SPI peripheral, sets pin GPIO functions for MISO/MOSI/SCK,
     *        configures CSn as GPIO output and sets it to deasserted (high).
     */
    void init_spi();

protected: // helper functions (use as macros)
    /** @brief Asserts Chip Select pin low (active). */
    __always_inline void select() { gpio_put(m_csn, 0); }
    /** @brief Deasserts Chip Select pin high (inactive). */
    __always_inline void deselect() { gpio_put(m_csn, 1); }

public:
    /**
     * @brief Constructs a HighSPI wrapper instance.
     * @param spi Hardware SPI peripheral instance (spi0 or spi1).
     * @param miso GPIO pin for MISO / RX.
     * @param csn GPIO pin for Chip Select (active-low).
     * @param sck GPIO pin for SPI Clock.
     * @param mosi GPIO pin for MOSI / TX.
     * @param baudrate SPI clock frequency in Hz (e.g. 10000000 for 10MHz).
     */
    HighSPI(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint baudrate);
};
