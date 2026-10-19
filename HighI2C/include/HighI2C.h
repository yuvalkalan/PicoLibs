#pragma once
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <cstring>

/**
 * @brief Reusable high-level I2C hardware wrapper class.
 * 
 * Provides safe, convenient single-byte and burst read/write transactions,
 * peripheral initialization, and GPIO pull-up configuration on the RP2040/RP2350.
 */
class HighI2C
{
protected:
    i2c_inst_t *m_i2c;      ///< Pointer to hardware I2C peripheral instance (i2c0 or i2c1)
    uint8_t m_device_address; ///< 7-bit target device I2C address
    uint m_baudrate;        ///< I2C clock frequency in Hz
    uint m_sda, m_scl;      ///< GPIO pin assignments for SDA and SCL

protected:
    /**
     * @brief Transmits a single command byte with no trailing register address.
     * @param cmd Command byte.
     */
    void write_command(uint8_t cmd);

    /**
     * @brief Writes a single data byte into a specified device register.
     * @param reg_address Target register address.
     * @param data Byte value to write.
     */
    void write_single_byte(uint8_t reg_address, const uint8_t data);

    /**
     * @brief Reads a single data byte from a specified device register.
     * @param reg_address Target register address.
     * @return Byte value read from device.
     */
    uint8_t read_single_byte(uint8_t reg_address);

    /**
     * @brief Writes a burst buffer of bytes starting at a specified register.
     * @param reg_address Starting register address.
     * @param buffer Pointer to data bytes to write.
     * @param bytes Number of bytes to transmit.
     * @param single_buffer When true, uses single-buffer contiguous DMA/I2C transfer.
     */
    void write_burst(uint8_t reg_address, const uint8_t *buffer, size_t bytes, bool single_buffer = true);

    /**
     * @brief Reads a burst buffer of bytes starting at a specified register.
     * @param reg_address Starting register address.
     * @param buffer Pointer to destination array.
     * @param bytes Number of bytes to read.
     */
    void read_burst(uint8_t reg_address, uint8_t *buffer, size_t bytes);

    /**
     * @brief Initializes hardware I2C peripheral at configured baud rate, sets pin functions, and enables internal pull-ups.
     */
    void init_i2c();

public:
    /**
     * @brief Constructs a HighI2C wrapper object.
     * @param i2c Hardware I2C port (i2c0 or i2c1).
     * @param device_address 7-bit slave device address.
     * @param sda GPIO pin for SDA line.
     * @param scl GPIO pin for SCL line.
     * @param baudrate I2C clock speed in Hz.
     */
    HighI2C(i2c_inst_t *i2c, uint8_t device_address, uint sda, uint scl, uint baudrate);
};
