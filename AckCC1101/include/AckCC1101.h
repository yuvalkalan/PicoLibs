/**
 * @file AckCC1101.h
 * @brief Connectionless, unsequenced datagram protocol with automatic acknowledgments (ACK/ARQ) over CC1101 RF.
 *
 * AckCC1101 operates similarly to UDP with acknowledgments. It is connectionless (no 3-way handshake)
 * and unsequenced (packets are delivered immediately without reordering or stream reassembly).
 * Packets are automatically retransmitted up to N times if an acknowledgment is not received,
 * after which the packet is dropped without dropping connection state.
 *
 * Large packets are NOT split into smaller ones; attempting to send more data than can fit in
 * a single CC1101 packet raises an error and drops the transmission.
 */

#pragma once

#include "CC1101.h"
#include "MultiCore.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include <vector>
#include <queue>
#include <unordered_map>
#include <algorithm>

#define ACK_CC1101_MAX_RETRIES 20
#define ACK_CC1101_TRANSMIT_TIMEOUT_FACTOR 3
#define ACK_CC1101_RTO_FACTOR (ACK_CC1101_TRANSMIT_TIMEOUT_FACTOR * 2)

/**
 * @brief Maximum user payload size in bytes that fits in a single unfragmented CC1101 packet.
 * Calculated as CC1101_MAX_PACKET_LENGTH (62) - header bytes following length byte (sizeof(AckCC1101::AckPacketHeader) - 1 = 5) = 57 bytes.
 */
#define ACK_MAX_PAYLOAD_SIZE CC1101_MAX_PACKET_LENGTH - sizeof(AckCC1101::AckPacketHeader) + 1

class AckCC1101 : public CC1101
{
public:
    /**
     * @brief Error codes reported by AckCC1101.
     */
    enum class Error : uint8_t
    {
        NONE = 0,            ///< No error
        PAYLOAD_TOO_LARGE,   ///< Attempted to send payload exceeding single CC1101 packet capacity
        INVALID_DESTINATION, ///< No destination address provided or configured
        TRANSMIT_FAILED,     ///< Hardware transmission failed
        RETRY_LIMIT_EXCEEDED ///< Retries exhausted without receiving ACK; packet dropped
    };

    /**
     * @brief Packet header flags.
     */
    struct __attribute__((packed)) AckFlags
    {
        bool ack : 1;         ///< 1 if this is an ACK packet, 0 for DATA packet
        bool rssi_low : 1;    ///< Receiver RSSI below low threshold
        bool rssi_high : 1;   ///< Receiver RSSI above high threshold
        uint8_t reserved : 5; ///< Reserved for future extensions
    };

    /**
     * @brief Header structure prepended to all AckCC1101 over-the-air packets.
     * Inherits from CC1101::PacketHeader (length, rx_addr, tx_addr).
     */
    struct __attribute__((packed)) AckPacketHeader : public CC1101::PacketHeader
    {
        AckFlags flags = {0}; ///< Packet control flags
        uint16_t id = 0;      ///< Unique transaction/packet ID (or acknowledged ID for ACK)
    };

    /**
     * @brief Low-level CC1101 FIFO packet layout.
     */
    struct __attribute__((packed)) AckPacket
    {
        AckPacketHeader header;
        uint8_t payload[CC1101_FIFOBUFFER - sizeof(header)] = {0};
    };

    /**
     * @brief User-facing message container for single-packet datagrams.
     */
    struct __attribute__((packed)) Msg
    {
        uint8_t length = 0;                       ///< Payload length in bytes (<= ACK_MAX_PAYLOAD_SIZE)
        uint8_t sender_addr = 0;                  ///< Node address of transmitter
        int8_t rssi = 0;                          ///< Received signal strength in dBm
        uint8_t data[ACK_MAX_PAYLOAD_SIZE] = {0}; ///< Datagram payload buffer
    };

private:
    struct OutgoingPacketHandler
    {
        AckPacket packet;
        uint8_t retries = 0;
    };

    struct PendingAck
    {
        uint8_t addr;
        uint16_t id;
    };

private:
    uint8_t m_target_addr = 0;
    uint8_t m_max_retries = ACK_CC1101_MAX_RETRIES;
    volatile Error m_last_error = Error::NONE;

    volatile uint16_t m_next_packet_id = 0;
    volatile uint32_t m_tx_timeout_us = 0;
    volatile absolute_time_t m_last_receive_us = 0;
    volatile absolute_time_t m_last_transmit_us = 0;
    volatile absolute_time_t m_last_ack_us = 0;

    volatile int8_t m_rx_power_dbm = CC1101_RSSI_TARGET_BOTTOM;

    std::unordered_map<uint16_t, OutgoingPacketHandler> m_sending_packets;
    std::vector<PendingAck> m_pending_acks;
    std::queue<Msg> m_received_msgs;
    std::vector<uint16_t> m_recent_rx_ids;

private:
    bool update_rx();
    bool update_tx();
    bool can_transmit();
    void calibrate_tx_speed();
    bool is_duplicate(uint16_t id);
    void record_rx_id(uint16_t id);

public:
    /**
     * @brief Initializes CC1101 hardware, sets up SPI, registers, and calibrates TX timing.
     */
    void init() override;

    /**
     * @brief Sends a datagram to the specified destination address with automatic ACK retries.
     * @param rx_addr Destination radio address.
     * @param msg Datagram message containing length and payload.
     * @return true if queued successfully, false if payload exceeds packet limits.
     */
    bool send(uint8_t rx_addr, const Msg &msg);

    /**
     * @brief Sends a datagram to the default target address with automatic ACK retries.
     * @param msg Datagram message containing length and payload.
     * @return true if queued successfully, false on error.
     */
    bool send(const Msg &msg);

    /**
     * @brief Sends raw buffer payload to the specified destination address.
     * @param rx_addr Destination radio address.
     * @param data Pointer to raw data.
     * @param length Number of bytes to send (must be <= ACK_MAX_PAYLOAD_SIZE).
     * @return true if queued successfully, false if length exceeds maximum packet size.
     */
    bool send(uint8_t rx_addr, const void *data, uint8_t length);

    /**
     * @brief Sends raw buffer payload to the default target address.
     * @param data Pointer to raw data.
     * @param length Number of bytes to send (must be <= ACK_MAX_PAYLOAD_SIZE).
     * @return true if queued successfully, false if length exceeds maximum packet size.
     */
    bool send(const void *data, uint8_t length);

    /**
     * @brief Retrieves the next available received datagram from the RX queue.
     * @param msg Reference to Msg structure populated with received payload and metadata.
     * @param timeout_ms Maximum time to wait in milliseconds.
     * @return true if a message was retrieved, false on timeout.
     */
    bool receive(Msg &msg, uint32_t timeout_ms = 0);

    /**
     * @brief Protocol engine tick function. Processes incoming RF packets, generates ACKs,
     *        and manages retransmissions. Recommended to be run in a loop on Core 1.
     * @return true under normal operation.
     */
    bool update();

    /**
     * @brief Checks if there are received messages waiting to be read.
     * @return true if one or more messages are available.
     */
    bool have_data();

    /**
     * @brief Checks if the transmitter is idle (all packets acknowledged or dropped, no pending ACKs).
     * @return true if TX queue and pending ACKs are empty.
     */
    bool is_idle();

    /**
     * @brief Clears the incoming message queue.
     */
    void clear_rx();

    /**
     * @brief Clears the outgoing unacknowledged packet queue.
     */
    void clear_tx();

    /**
     * @brief Sets the default destination address for subsequent send() calls.
     * @param target_addr Destination node address.
     */
    void set_target_address(uint8_t target_addr);

    /**
     * @brief Returns the currently configured default destination address.
     * @return Destination node address byte.
     */
    uint8_t get_target_address() const;

    /**
     * @brief Configures maximum retransmission attempts before dropping an unacknowledged packet.
     * @param retries Maximum retry count.
     */
    void set_max_retries(uint8_t retries);

    /**
     * @brief Returns current maximum retry setting.
     * @return Retry count.
     */
    uint8_t get_max_retries() const;

    /**
     * @brief Retrieves and resets the last protocol error code.
     * @return Error enum value.
     */
    Error get_last_error();

    /**
     * @brief Checks whether the radio link is considered active.
     * In connectionless protocol, returns true once initialized and target address is valid.
     * @return true if radio is active and operational.
     */
    bool is_connected();

public:
    /**
     * @brief Constructs an AckCC1101 connectionless acknowledged transport instance.
     * @param spi Hardware SPI instance pointer (spi0 or spi1).
     * @param miso GPIO pin for MISO.
     * @param csn GPIO pin for CSn.
     * @param sck GPIO pin for SCK.
     * @param mosi GPIO pin for MOSI.
     * @param gdo2 GPIO pin for GDO2.
     * @param gdo0 GPIO pin for GDO0.
     * @param freq Frequency band preset enum.
     * @param mode Modem configuration preset.
     * @param channel RF channel number.
     * @param address Local device address.
     * @param target_address Optional default destination address (0 = unspecified).
     */
    AckCC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi,
              uint gdo2, uint gdo0, uint8_t freq, uint8_t mode,
              uint8_t channel, uint8_t address, uint8_t target_address = 0);
};
