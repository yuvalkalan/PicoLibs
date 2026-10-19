#pragma once

#include "stdio.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"
#include "configuration.h"
#include <string>
#include <string.h>
#include "Logger.h"
#include "HighSPI.h"

#define CC1101_SPI_BAUDRATE 10'000'000 // 10MHZ

/**
 * @brief Driver class for the Texas Instruments CC1101 Sub-1GHz RF Transceiver.
 * 
 * Provides packetized transmission and reception over SPI, hardware address filtering,
 * automatic CRC checks, variable data rates (GFSK, MSK, OOK), frequency band selection
 * (315, 434, 868, 915 MHz), and output power control.
 */
class CC1101 : public HighSPI
{
public:
    /**
     * @brief Fixed packet header prepended to all over-the-air transmissions.
     */
    struct __attribute__((packed)) PacketHeader
    {
        uint8_t length;  ///< Total packet length (header + payload) excluding length byte
        uint8_t rx_addr; ///< Destination receiver address used for hardware filtering
        uint8_t tx_addr; ///< Source transmitter address
    };

    /**
     * @brief Complete transmission packet buffer with header and payload storage.
     */
    struct __attribute__((packed)) Packet
    {
        PacketHeader header;
        uint8_t payload[CC1101_FIFOBUFFER - sizeof(header)] = {0};

        /**
         * @brief Formats packet metadata and ASCII payload into a human-readable string.
         * @return String representation of the packet.
         */
        std::string to_string() const
        {
            char buffer[256];
            sprintf(buffer, "(%d)\t %02X -> %02X", header.length, header.tx_addr, header.rx_addr);
            return std::string(buffer) + std::string((char *)payload);
        }
    };

protected: // hardware pins variables
    uint m_gdo2;
    uint m_gdo0;

protected: // variables
    uint8_t m_freq;
    uint8_t m_mode;
    uint8_t m_channel;
    uint8_t m_address;

protected: // hardware api
    /** @brief Enters low-power sleep mode (SPWD strobe). */
    void power_down();
    /** @brief Wakes transceiver up from power down and re-enters RX mode. */
    void wakeup();
    /** @brief Issues a hardware software-reset strobe sequence (SRES). */
    void reset();

protected: // software configuration api
    /** @brief Configures RF channel number in the CHANNR register. */
    void set_channel(uint8_t channel);
    /** @brief Configures frequency synthesizer base band registers and power ramp table. */
    void set_ISM(uint8_t ism_freq);
    /** @brief Configures modem register presets (modulation and data rates). */
    void set_mode(uint8_t mode);

public: // work modes
    /** @brief Transitions radio into IDLE state (SIDLE strobe). */
    void idle_workmode();
    /** @brief Transitions radio to TX state to transmit loaded FIFO contents (STX strobe). */
    void transmit_workmode();
    /** @brief Transitions radio to continuous receive state (SRX strobe). */
    void receive_workmode();
    /** @brief Calibrates and holds the frequency synthesizer in Fast TX Ready state (SFSTXON). */
    void fstxon_workmode();

protected: // transmit and receive sub-functions
    /** @brief Reads available burst payload out of RX FIFO if not in overflow state. */
    bool rx_payload_burst(Packet &packet);
    /** @brief Reads current live RSSI reading in dBm from transceiver register. */
    int8_t get_live_rssi();

protected: // helper functions (use as macros)
    __always_inline bool in_idle_mode() { return (read_single_byte(CC1101_MARCSTATE | CC1101_READ_SINGLE_BYTE) & 0x1F) == 0x01; }
    __always_inline bool in_rx_mode() { return (read_single_byte(CC1101_MARCSTATE | CC1101_READ_SINGLE_BYTE) & 0x1F) == 0x0D; }
    __always_inline bool in_tx_mode() { return (read_single_byte(CC1101_MARCSTATE | CC1101_READ_SINGLE_BYTE) & 0x1F) == 0x13; }
    __always_inline bool in_fstxon_mode() { return (read_single_byte(CC1101_MARCSTATE | CC1101_READ_SINGLE_BYTE) & 0x1F) == 0x12; }

    __always_inline void wait_idle() // Wait until enter idle mode
    {
        while (!in_idle_mode())
            ;
    }
    __always_inline void wait_rx() // Wait until enter rx mode
    {
        while (!in_rx_mode())
            ;
    }
    __always_inline void wait_tx() // Wait until enter tx mode
    {
        while (!in_tx_mode())
            ;
    }
    __always_inline void wait_fstxon() // Wait until enter FSTXON mode
    {
        while (!in_fstxon_mode())
            ;
    }
    __always_inline void wait_finish_tx() // can set to tx only if current in idle or fstxon mode
    {
        while (!(in_idle_mode() || in_fstxon_mode()))
            ;
    }

    __always_inline void flush_rx()
    {
        strobe(CC1101_SFRX);
    }
    __always_inline void flush_tx()
    {
        strobe(CC1101_SFTX);
    }

public: // transmit and receive functions
    /**
     * @brief Sets local node address for hardware address filtering.
     * @param addr Local address byte (0x00 is broadcast).
     */
    void set_myaddr(uint8_t addr);

    /**
     * @brief Transmits a packet over the air.
     * @param packet Packet structure containing header and payload.
     * @return true if transmission succeeded, false if packet exceeded maximum length.
     */
    bool send_packet(Packet &packet);

    /**
     * @brief Reads a completed packet from the RX FIFO, validating CRC and extracting signal metrics.
     * @param packet Reference to packet structure to populate.
     * @param rssi_dbm Output parameter populated with received signal strength in dBm.
     * @param lqi Output parameter populated with link quality indicator.
     * @return true if packet was valid and passed CRC, false otherwise.
     */
    bool get_payload(Packet &packet, int8_t &rssi_dbm, uint8_t &lqi);

    /**
     * @brief Checks if an RF packet has been received and sync word detected (via GDO2).
     * @return true if packet is ready in FIFO, false otherwise.
     */
    bool packet_available();

    /**
     * @brief Configures transmitter output power level.
     * @param dBm Target output power in dBm (e.g. -30, -20, -15, -10, 0, 5, 7, 10 dBm).
     */
    void set_output_power_level(int8_t dBm);

public: // static convertors function
    /**
     * @brief Converts raw 2's complement RSSI register byte to signed dBm value.
     * @param Rssi_hex Raw byte from RSSI register or appended packet byte.
     * @return Signal strength in dBm.
     */
    static int8_t rssi_convert(uint8_t Rssi_hex);

    /**
     * @brief Extracts Link Quality Indication (LQI) from raw appended byte.
     * @param lqi Raw LQI byte from FIFO.
     * @return 7-bit LQI value.
     */
    static uint8_t lqi_convert(uint8_t lqi);

    /**
     * @brief Checks whether packet passed hardware CRC verification.
     * @param lqi Raw byte containing CRC bit (bit 7).
     * @return Non-zero if CRC passed, 0 if CRC failed.
     */
    static uint8_t check_crc(uint8_t lqi);

public:
    /**
     * @brief Initializes SPI bus, GDO interrupt/status pins, registers, and sets mode to RX.
     */
    virtual void init();

    /**
     * @brief Constructs a CC1101 transceiver driver instance.
     * @param spi Hardware SPI instance pointer (spi0 or spi1).
     * @param miso GPIO pin for MISO / SPI RX.
     * @param csn GPIO pin for Chip Select (active low).
     * @param sck GPIO pin for SPI Clock.
     * @param mosi GPIO pin for MOSI / SPI TX.
     * @param gdo2 GPIO pin connected to CC1101 GDO2.
     * @param gdo0 GPIO pin connected to CC1101 GDO0.
     * @param freq Frequency preset enum (e.g. CC1101_FREQ_434MHZ, CC1101_FREQ_868MHZ).
     * @param mode Modem configuration preset (0x01: 1.2kbps GFSK, 0x02: 38.4kbps GFSK, etc.).
     * @param channel Initial RF channel index.
     * @param address Node device address for hardware filtering.
     */
    CC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint gdo2, uint gdo0, uint8_t freq, uint8_t mode, uint8_t channel, uint8_t address);
};
