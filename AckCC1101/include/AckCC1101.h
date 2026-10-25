/**
 * @file AckCC1101.h
 * @brief Connectionless, unsequenced datagram protocol with acknowledgment checking over CC1101 RF.
 *
 * AckCC1101 operates similarly to UDP with acknowledgments. It is connectionless (no 3-way handshake)
 * and unsequenced (packets are delivered immediately without reordering or stream reassembly).
 *
 * Packets are transmitted exactly ONCE with NO RETRIES. The sender tracks outgoing packets and checks
 * for acknowledgments (ACKs) sent back by the receiver. If an acknowledgment is not received within
 * the timeout window, the packet is cleared without retransmission.
 *
 * Large packets are NOT split into smaller ones; attempting to send more data than can fit in
 * a single CC1101 packet raises an error and rejects the transmission.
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

#define ACK_CC1101_DEFAULT_TIMEOUT_MS 20
#define ACK_CC1101_TRANSMIT_TIMEOUT_FACTOR 3
#define ACK_CC1101_RTO_FACTOR (ACK_CC1101_TRANSMIT_TIMEOUT_FACTOR * 2)

/**
 * @brief Maximum user payload size in bytes that fits in a single unfragmented CC1101 packet.
 * Calculated as CC1101_MAX_PACKET_LENGTH (62) - header bytes following length byte (5) = 57 bytes.
 */
#define ACK_MAX_PAYLOAD_SIZE (CC1101_MAX_PACKET_LENGTH - sizeof(AckCC1101::AckPacketHeader) + 1)

class AckCC1101 : public CC1101
{
public:
    /**
     * @brief Error codes reported by AckCC1101.
     */
    enum class Error : uint8_t
    {
        NONE = 0,               ///< No error
        PAYLOAD_TOO_LARGE,      ///< Attempted to send payload exceeding single CC1101 packet capacity
        INVALID_DESTINATION,    ///< No destination address provided or configured
        TRANSMIT_FAILED,        ///< Hardware transmission failed
        ACK_TIMEOUT,            ///< No ACK received within timeout window (packet was sent once, not retried)
        RETRY_LIMIT_EXCEEDED = ACK_TIMEOUT ///< Maintained for backward compatibility
    };

    /**
     * @brief Packet header flags.
     */
    struct __attribute__((packed)) AckFlags
    {
        bool ack : 1;           ///< 1 if this is an ACK packet, 0 for DATA packet
        bool rssi_low : 1;      ///< Receiver RSSI below low threshold
        bool rssi_high : 1;     ///< Receiver RSSI above high threshold
        uint8_t reserved : 5;   ///< Reserved for future extensions
    };

    /**
     * @brief Header structure prepended to all AckCC1101 over-the-air packets.
     * Inherits from CC1101::PacketHeader (length, rx_addr, tx_addr).
     */
    struct __attribute__((packed)) AckPacketHeader : public CC1101::PacketHeader
    {
        AckFlags flags = {0};   ///< Packet control flags
        uint16_t id = 0;        ///< Unique transaction/packet ID (or acknowledged ID for ACK)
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
        uint8_t length = 0;                                ///< Payload length in bytes (<= ACK_MAX_PAYLOAD_SIZE)
        uint8_t sender_addr = 0;                           ///< Node address of transmitter
        int8_t rssi = 0;                                   ///< Received signal strength in dBm
        uint8_t data[ACK_MAX_PAYLOAD_SIZE] = {0};          ///< Datagram payload buffer
    };

private:
    struct AwaitingAck
    {
        uint8_t rx_addr;
        absolute_time_t sent_time;
    };

    struct PendingAck
    {
        uint8_t addr;
        uint16_t id;
    };

private:
    uint8_t m_target_addr = 0;
    uint32_t m_ack_timeout_us = ACK_CC1101_DEFAULT_TIMEOUT_MS * 1000;
    volatile Error m_last_error = Error::NONE;

    volatile uint16_t m_next_packet_id = 0;
    volatile uint16_t m_last_sent_id = 0;
    volatile uint16_t m_last_acked_id = 0;
    volatile bool m_last_sent_acked = false;

    volatile uint32_t m_tx_timeout_us = 0;
    volatile absolute_time_t m_last_receive_us = 0;
    volatile absolute_time_t m_last_transmit_us = 0;
    volatile absolute_time_t m_last_ack_us = 0;

    volatile int8_t m_rx_power_dbm = CC1101_RSSI_TARGET_BOTTOM;

    std::queue<AckPacket> m_tx_queue;
    std::unordered_map<uint16_t, AwaitingAck> m_awaiting_acks;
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
     * @brief Sends a datagram to the specified destination address once with no retries.
     * @param rx_addr Destination radio address.
     * @param msg Datagram message containing length and payload.
     * @return true if queued successfully, false if payload exceeds packet limits.
     */
    bool send(uint8_t rx_addr, const Msg &msg);

    /**
     * @brief Sends a datagram to the default target address once with no retries.
     * @param msg Datagram message containing length and payload.
     * @return true if queued successfully, false on error.
     */
    bool send(const Msg &msg);

    /**
     * @brief Sends raw buffer payload to the specified destination address once with no retries.
     * @param rx_addr Destination radio address.
     * @param data Pointer to raw data.
     * @param length Number of bytes to send (must be <= ACK_MAX_PAYLOAD_SIZE).
     * @return true if queued successfully, false if length exceeds maximum packet size.
     */
    bool send(uint8_t rx_addr, const void *data, uint8_t length);

    /**
     * @brief Sends raw buffer payload to the default target address once with no retries.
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
     *        transmits queued packets (single shot), and checks for received ACKs.
     *        Recommended to be run in a loop on Core 1.
     * @return true under normal operation.
     */
    bool update();

    /**
     * @brief Checks if there are received messages waiting to be read.
     * @return true if one or more messages are available.
     */
    bool have_data();

    /**
     * @brief Checks if the transmitter is completely idle (TX queue empty, no pending ACKs, and no packets awaiting ACK).
     * @return true if idle and ready for next transmission.
     */
    bool is_idle();

    /**
     * @brief Checks if the physical transmit queue and pending ACKs are empty, regardless of awaiting ACKs.
     * @return true if ready to accept another packet into the TX queue.
     */
    bool is_tx_idle();

    /**
     * @brief Checks if an acknowledgment is currently pending for any transmitted packet.
     * @return true if waiting for an ACK.
     */
    bool is_ack_pending();

    /**
     * @brief Checks if the most recently sent packet has been acknowledged.
     * @return true if last sent packet was acknowledged.
     */
    bool was_last_packet_acked() const;

    /**
     * @brief Returns the ID of the last successfully acknowledged packet.
     * @return Transaction ID.
     */
    uint16_t get_last_acked_id() const;

    /**
     * @brief Clears the incoming message queue.
     */
    void clear_rx();

    /**
     * @brief Clears the outgoing packet queue and awaiting ACK records.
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
     * @brief Sets the timeout window for checking acknowledgments.
     * @param timeout_ms Timeout in milliseconds.
     */
    void set_ack_timeout_ms(uint32_t timeout_ms);

    /**
     * @brief Returns the current ACK timeout in milliseconds.
     * @return Timeout in milliseconds.
     */
    uint32_t get_ack_timeout_ms() const;

    /**
     * @brief Legacy compatibility: retries are disabled (always 0).
     */
    void set_max_retries(uint8_t retries) { (void)retries; }

    /**
     * @brief Legacy compatibility: retries are disabled (always 0).
     */
    uint8_t get_max_retries() const { return 0; }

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
     * @brief Constructs an AckCC1101 connectionless transport instance.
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
