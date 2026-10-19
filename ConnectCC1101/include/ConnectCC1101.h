/**
 * ConnectCC1101 is a reliable, connection-oriented transport layer built on top of your base CC1101 driver.
 *  It implements a TCP-like protocol over Sub-GHz RF, handling 3-way handshakes (SYN → SYN-ACK → ACK),
 *  message fragmentation and reassembly (up to 1022 bytes of payload), automatic retransmissions,
 *  and closed-loop TX power control based on RSSI feedback.
 */

#pragma once
#include "CC1101.h"
#include "MultiCore.h"
#include <unordered_map>
#include <algorithm>
#include <vector>
#include "pico/rand.h"

#define MAX_MSG_SIZE 1024 // make sure this is even!
#define TCP_MAX_RETRIES 20
#define TCP_TRANSMIT_TIMEOUT_FACTOR 3
#define TCP_RTO_FACTOR TCP_TRANSMIT_TIMEOUT_FACTOR * 2 // retransmission timeout

class ConnectCC1101 : public CC1101
{
private:
    struct __attribute__((packed)) TCPFlags
    {
        bool syn : 1;       // syn flag bit
        bool ack : 1;       // ack flag bit
        bool rssi_low : 1;  // rssi low flag bit
        bool rssi_high : 1; // rssi high flag bit
        bool start : 1;     // start of message flag bit
    };

    struct __attribute__((packed)) TCPPacketHeader : public CC1101::PacketHeader
    {
        TCPFlags flags = {0};
        uint16_t ack = 0;
        uint16_t syn = 0;
    };

    struct __attribute__((packed)) TCPPacket
    {
        TCPPacketHeader header;
        uint8_t payload[CC1101_FIFOBUFFER - sizeof(header)];
    };

    struct __attribute__((packed)) TCPPacketHandler
    {
        TCPPacket packet;
        uint8_t retries = 0;
    };

    struct PendingAck
    {
        uint8_t addr;
        uint16_t syn;
    };

public:
    /**
     * @brief User-level message container supporting large payloads (up to MAX_MSG_SIZE bytes)
     *        which are transparently fragmented and reassembled by ConnectCC1101.
     */
    struct __attribute__((packed)) Msg
    {
        uint16_t length;                                ///< Length of data payload in bytes
        uint8_t data[MAX_MSG_SIZE - sizeof(length)] = {0}; ///< Raw data bytes
    };

private: // synconize data
    volatile uint16_t m_ack;
    volatile uint16_t m_syn;
    volatile uint8_t m_rx_addr = 0;
    volatile uint16_t m_msg_length = 0;

private: // tx-rx clocks
    volatile uint32_t m_tx_timeout_us;
    volatile absolute_time_t m_last_receive_us;
    volatile absolute_time_t m_last_transmit_us;

private: // packets data structures
    std::unordered_map<uint16_t, TCPPacketHandler> m_sending_packets;
    std::unordered_map<uint16_t, TCPPacket> m_received_packets;
    std::vector<PendingAck> m_pending_acks;

private: // power control
    volatile int8_t m_tx_power_dbm = CC1101_TX_MIN_POWER;
    volatile int8_t m_rx_power_dbm = CC1101_RSSI_TARGET_BOTTOM;

private:
    bool update_tx();
    bool update_rx();
    void update_tx_power(TCPPacket &packet);
    void clear_rx();
    bool can_transmit();
    void calibrate_tx_speed();
    uint16_t check_bytes_received();

public:
    /**
     * @brief Fragments a user message into numbered packets and queues them for reliable transmission.
     * @param msg Reference to message to send.
     */
    void send(Msg &msg);

    /**
     * @brief Reassembles incoming packets into a completed message payload.
     * @param msg Destination Msg struct where reassembled data is stored.
     * @param timeout_ms Maximum time to wait in milliseconds.
     * @return true if complete message was successfully received and reassembled, false on timeout.
     */
    bool receive(Msg &msg, uint32_t timeout_ms);

    /**
     * @brief Protocol engine tick function. Processes pending ACKs, incoming packets,
     *        and retransmissions. Recommended to be run in a loop on Core 1.
     * @return true under normal operation, false if maximum retries exceeded.
     */
    bool update(); // run this on a different core

    /**
     * @brief Initiates a 3-way handshake (SYN -> SYN-ACK -> ACK) to connect to a remote radio node.
     * @param rx_addr Destination radio node address.
     * @param timeout_ms Maximum time to wait for connection handshake.
     * @return true if connection established successfully, false otherwise.
     */
    bool connect(uint8_t rx_addr, uint32_t timeout_ms);

    /**
     * @brief Waits for an incoming connection request and completes the 3-way handshake as a server.
     * @param timeout_ms Maximum time to wait for incoming connection.
     * @return true if client connected successfully, false on timeout.
     */
    bool accept(uint32_t timeout_ms);

    /**
     * @brief Closes the active connection and resets internal queues and sequence counters.
     */
    void disconnect();

    /**
     * @brief Checks if a connection is currently established with a peer.
     * @return true if connected, false otherwise.
     */
    bool is_connected();

    /**
     * @brief Checks whether all TX/RX packet queues and pending ACKs have cleared.
     * @return true if idle, false if packets are in-flight.
     */
    bool is_idle();

    /**
     * @brief Checks if one or more received packets are awaiting extraction in receive buffer.
     * @return true if received data is available.
     */
    bool have_data();

    /**
     * @brief Initializes CC1101 hardware and performs automatic TX timing calibration.
     */
    void init() override;

public:
    /**
     * @brief Constructs a ConnectCC1101 reliable transport layer instance.
     * @param spi Hardware SPI instance pointer.
     * @param miso GPIO pin for MISO.
     * @param csn GPIO pin for CSn.
     * @param sck GPIO pin for SCK.
     * @param mosi GPIO pin for MOSI.
     * @param gdo2 GPIO pin for GDO2.
     * @param gdo0 GPIO pin for GDO0.
     * @param freq Frequency band preset.
     * @param mode Modem modulation/speed preset.
     * @param channel RF channel number.
     * @param address Node device address.
     */
    ConnectCC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint gdo2, uint gdo0, uint8_t freq, uint8_t mode, uint8_t channel, uint8_t address);
};
