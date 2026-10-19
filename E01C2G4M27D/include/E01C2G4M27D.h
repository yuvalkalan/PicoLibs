#pragma once
#include "HighSPI.h"
#include "hardware/timer.h"
#include <string.h>
#include "E01C2G4M27D_REG.h"

#define SPI_SPEED 10'000'000 // 10MHZ

/**
 * @brief Driver class for the E01C-2G4M27D / nRF24L01+ 2.4GHz RF Transceiver with PA+LNA.
 * 
 * Inherits from HighSPI to manage Enhanced ShockBurst packet handling, 6-pipe multi-receiver
 * operation, automatic ACKs, power amplifier levels, and data rates (250kbps, 1Mbps, 2Mbps).
 */
class E01C2G4M27D : public HighSPI
{
private:
    uint m_ce, m_irq;
    uint8_t m_payload_size;

public:
    /**
     * @brief Constructs an E01C-2G4M27D transceiver instance.
     * @param spi Hardware SPI port pointer (spi0 or spi1).
     * @param ce GPIO pin connected to Chip Enable (CE).
     * @param csn GPIO pin connected to SPI Chip Select (CSn).
     * @param sck GPIO pin connected to SPI Clock (SCK).
     * @param mosi GPIO pin connected to SPI MOSI / TX.
     * @param miso GPIO pin connected to SPI MISO / RX.
     * @param irq GPIO pin connected to active-low Interrupt Request (IRQ).
     */
    E01C2G4M27D(spi_inst_t *spi, uint ce, uint csn, uint sck, uint mosi, uint miso, uint irq);

    /**
     * @brief Initializes SPI bus, CE/IRQ GPIO pins, resets status, and configures default RF settings.
     */
    void init();

    // Configuration
    /**
     * @brief Sets the RF channel frequency (2400 + channel MHz).
     * @param channel RF channel number (0 to 125).
     */
    void set_channel(uint8_t channel); // 0-125

    /**
     * @brief Sets the Power Amplifier (PA) output power level.
     * @param level Power level (0: Min / -18dBm, 1: Low / -12dBm, 2: High / -6dBm, 3: Max / 0dBm, +20dBm with PA).
     */
    void set_PA_level(uint8_t level);  // 0: Min, 3: Max

    /**
     * @brief Sets the over-the-air RF data transmission rate.
     * @param rate Data rate selector (0: 1Mbps, 1: 2Mbps, 2: 250kbps).
     */
    void set_data_rate(uint8_t rate);  // 0: 1Mbps, 1: 2Mbps, 2: 250kbps

    // Pipe addressing
    /**
     * @brief Configures 5-byte address for the transmit writing pipe.
     * @param address Pointer to 5-byte target receiver address array.
     */
    void open_writing_pipe(const uint8_t *address);

    /**
     * @brief Configures address for one of the 6 data reading pipes.
     * @param number Reading pipe number (0 to 5).
     * @param address Pointer to pipe address array (5 bytes for pipes 0-1, 1 byte LSB for pipes 2-5).
     */
    void open_reading_pipe(uint8_t number, const uint8_t *address);

    // Operation
    /**
     * @brief Puts transceiver into RX listening mode and asserts CE high.
     */
    void start_listening();

    /**
     * @brief Pulls CE low to leave RX listening mode for transmission or standby.
     */
    void stop_listening();

    // Data transfer
    /**
     * @brief Transmits a payload buffer over the active writing pipe.
     * @param buf Pointer to data to transmit.
     * @param len Number of bytes to transmit (max 32).
     * @return true if ACK received, false on max retries or failure.
     */
    bool write(const void *buf, uint8_t len);

    /**
     * @brief Checks if a packet is available in the RX FIFO.
     * @return true if data available to read, false otherwise.
     */
    bool available();

    /**
     * @brief Reads received payload out of the RX FIFO into user buffer.
     * @param buf Destination buffer pointer.
     * @param len Number of bytes to read (max 32).
     */
    void read(void *buf, uint8_t len);

    // Quality information
    /**
     * @brief Returns packet loss count (PLOS_CNT) and retransmit count (ARC_CNT) from OBSERVE_TX register.
     * @return Raw register 0x08 value.
     */
    uint8_t get_observe_tx(); // Returns Reg 0x08 (PLOS_CNT and ARC_CNT)

    /**
     * @brief Returns Received Power Detector (RPD) bit indicating if incoming signal is > -64 dBm.
     * @return true if strong carrier detected (> -64 dBm), false otherwise.
     */
    bool get_RPD();           // Returns Reg 0x09 bit 0 (Received Power Detector)

private: // helper functions (use as macros)
    __always_inline uint8_t readRegister(uint8_t reg) { return read_single_byte(E01C2G4M27D_CMD_R_REGISTER | (reg & 0x1F)); }
    __always_inline void writeRegister(uint8_t reg, uint8_t data) { write_single_byte(E01C2G4M27D_CMD_W_REGISTER | (reg & 0x1F), data); }
    __always_inline void readRegisterMulti(uint8_t reg, uint8_t *buffer, size_t bytes) { read_burst(E01C2G4M27D_CMD_R_REGISTER | (reg & 0x1F), buffer, bytes); }
    __always_inline void writeRegisterMulti(uint8_t reg, const uint8_t *buffer, size_t bytes) { write_burst(E01C2G4M27D_CMD_W_REGISTER | (reg & 0x1F), buffer, bytes); }
    __always_inline uint8_t get_status() { return strobe(0xFF); }
    __always_inline void ceLow() { gpio_put(m_ce, 0); }
    __always_inline void ceHigh() { gpio_put(m_ce, 1); }
    __always_inline void flush_tx() { strobe(E01C2G4M27D_CMD_FLUSH_TX); }
    __always_inline void flush_rx() { strobe(E01C2G4M27D_CMD_FLUSH_RX); }
};