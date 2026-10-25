#include "AckCC1101.h"
#include "Logger.h"

auto_init_recursive_mutex(ack_cc1101_mutex);

AckCC1101::AckCC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi,
                     uint gdo2, uint gdo0, uint8_t freq, uint8_t mode,
                     uint8_t channel, uint8_t address, uint8_t target_address)
    : CC1101(spi, miso, csn, sck, mosi, gdo2, gdo0, freq, mode, channel, address),
      m_target_addr(target_address)
{
    m_next_packet_id = (uint16_t)(get_rand_32() & 0xFFFF);
    if (m_next_packet_id == 0)
        m_next_packet_id = 1;
}

void AckCC1101::init()
{
    CC1101::init();
    calibrate_tx_speed();
    Logger::print(LogLevel::DEBUG, "AckCC1101 initialized. Address: 0x%02X, Target: 0x%02X\n", m_address, m_target_addr);
}

void AckCC1101::calibrate_tx_speed()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    Packet packet;
    packet.header.length = CC1101_MAX_PACKET_LENGTH;
    auto start_time_us = get_absolute_time();
    fstxon_workmode();
    for (int i = 0; i < 10; i++)
    {
        send_packet(packet);
    }
    wait_finish_tx();
    receive_workmode();
    auto end_time_us = get_absolute_time();
    m_tx_timeout_us = (uint32_t)((end_time_us - start_time_us) / 10);
    if (m_tx_timeout_us == 0)
        m_tx_timeout_us = 1000;
    Logger::print(LogLevel::DEBUG, "AckCC1101 tx timeout: %u us\n", m_tx_timeout_us);
}

bool AckCC1101::can_transmit()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    if (m_tx_queue.empty() && m_pending_acks.empty())
        return false;

    bool rto_expired = (get_absolute_time() - m_last_transmit_us) >= ACK_CC1101_RTO_FACTOR * m_tx_timeout_us;
    bool tx_timeout = (get_absolute_time() - m_last_receive_us) >= m_tx_timeout_us * ACK_CC1101_TRANSMIT_TIMEOUT_FACTOR;
    return rto_expired && tx_timeout;
}

bool AckCC1101::is_duplicate(uint16_t id)
{
    for (uint16_t recent_id : m_recent_rx_ids)
    {
        if (recent_id == id)
            return true;
    }
    return false;
}

void AckCC1101::record_rx_id(uint16_t id)
{
    if (m_recent_rx_ids.size() >= 16)
    {
        m_recent_rx_ids.erase(m_recent_rx_ids.begin());
    }
    m_recent_rx_ids.push_back(id);
}

bool AckCC1101::send(uint8_t rx_addr, const Msg &msg)
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);

    // Enforce single CC1101 packet limit: no splitting permitted
    if (msg.length > ACK_MAX_PAYLOAD_SIZE)
    {
        Logger::print(LogLevel::ERROR,
                      "AckCC1101: Message length (%u bytes) exceeds maximum single-packet limit (%u bytes). Packet dropped.\n",
                      msg.length, ACK_MAX_PAYLOAD_SIZE);
        m_last_error = Error::PAYLOAD_TOO_LARGE;
        return false;
    }

    uint8_t dest = (rx_addr != 0) ? rx_addr : m_target_addr;
    if (dest == 0)
    {
        Logger::print(LogLevel::ERROR, "AckCC1101: Cannot send datagram, destination address is 0x00\n");
        m_last_error = Error::INVALID_DESTINATION;
        return false;
    }

    AckPacket packet;
    packet.header.rx_addr = dest;
    packet.header.tx_addr = m_address;
    packet.header.flags.ack = false;
    packet.header.id = ++m_next_packet_id;
    if (m_next_packet_id == 0)
        m_next_packet_id = 1;

    packet.header.length = (sizeof(AckPacketHeader) - 1) + msg.length;
    if (msg.length > 0)
    {
        memcpy(packet.payload, msg.data, msg.length);
    }

    m_tx_queue.push(packet);
    m_last_sent_id = packet.header.id;
    m_last_sent_acked = false;

    Logger::print(LogLevel::TRACE, "AckCC1101: Queued single-shot packet ID %u to 0x%02X (%u bytes)\n",
                  packet.header.id, dest, msg.length);
    return true;
}

bool AckCC1101::send(const Msg &msg)
{
    return send(m_target_addr, msg);
}

bool AckCC1101::send(uint8_t rx_addr, const void *data, uint8_t length)
{
    if (length > ACK_MAX_PAYLOAD_SIZE)
    {
        Logger::print(LogLevel::ERROR,
                      "AckCC1101: Payload length (%u bytes) exceeds maximum single-packet limit (%u bytes). Packet dropped.\n",
                      length, ACK_MAX_PAYLOAD_SIZE);
        m_last_error = Error::PAYLOAD_TOO_LARGE;
        return false;
    }

    Msg msg;
    msg.length = length;
    if (data && length > 0)
    {
        memcpy(msg.data, data, length);
    }
    return send(rx_addr, msg);
}

bool AckCC1101::send(const void *data, uint8_t length)
{
    return send(m_target_addr, data, length);
}

bool AckCC1101::receive(Msg &msg, uint32_t timeout_ms)
{
    uint32_t start_ms = to_ms_since_boot(get_absolute_time());
    while (true)
    {
        {
            ScopedMutexRecursive lock(&ack_cc1101_mutex);
            if (!m_received_msgs.empty())
            {
                msg = m_received_msgs.front();
                m_received_msgs.pop();
                return true;
            }
        }
        if (timeout_ms == 0 || (to_ms_since_boot(get_absolute_time()) - start_ms) >= timeout_ms)
            break;
        sleep_ms(1);
    }
    return false;
}

bool AckCC1101::update_rx()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    while (packet_available())
    {
        int8_t rssi_dbm;
        uint8_t lqi;
        AckPacket packet;
        if (get_payload((Packet &)packet, rssi_dbm, lqi))
        {
            m_last_receive_us = get_absolute_time();
            m_rx_power_dbm = rssi_dbm;

            // Check if received packet is an ACK response
            if (packet.header.flags.ack)
            {
                auto it = m_awaiting_acks.find(packet.header.id);
                if (it != m_awaiting_acks.end())
                {
                    Logger::print(LogLevel::TRACE, "AckCC1101: rx ACK for packet ID %u\n", packet.header.id);
                    m_awaiting_acks.erase(it);
                    m_last_ack_us = get_absolute_time();
                    m_last_acked_id = packet.header.id;
                    if (packet.header.id == m_last_sent_id)
                    {
                        m_last_sent_acked = true;
                    }
                }
                else
                {
                    Logger::print(LogLevel::TRACE, "AckCC1101: rx duplicate/late ACK for ID %u\n", packet.header.id);
                }
            }
            else
            {
                // DATA packet: always schedule an ACK back to sender
                m_pending_acks.push_back({packet.header.tx_addr, packet.header.id});

                // Suppress duplicates from adding duplicate payload to RX queue
                if (is_duplicate(packet.header.id))
                {
                    Logger::print(LogLevel::WEAK_WARNING,
                                  "AckCC1101: Duplicate packet ID %u from 0x%02X. Re-sending ACK.\n",
                                  packet.header.id, packet.header.tx_addr);
                }
                else
                {
                    record_rx_id(packet.header.id);
                    Msg msg;
                    uint16_t header_len = sizeof(AckPacketHeader) - 1;
                    if (packet.header.length >= header_len)
                    {
                        msg.length = (uint8_t)(packet.header.length - header_len);
                        msg.sender_addr = packet.header.tx_addr;
                        msg.rssi = rssi_dbm;
                        if (msg.length > ACK_MAX_PAYLOAD_SIZE)
                            msg.length = ACK_MAX_PAYLOAD_SIZE;

                        if (msg.length > 0)
                        {
                            memcpy(msg.data, packet.payload, msg.length);
                        }

                        if (m_received_msgs.size() >= 32)
                        {
                            Logger::print(LogLevel::WARNING, "AckCC1101: RX queue overflow, dropping oldest datagram\n");
                            m_received_msgs.pop();
                        }
                        m_received_msgs.push(msg);
                        Logger::print(LogLevel::TRACE, "AckCC1101: rx datagram ID %u (%u bytes) from 0x%02X\n",
                                      packet.header.id, msg.length, packet.header.tx_addr);
                    }
                }
            }
        }
    }
    return true;
}

bool AckCC1101::update_tx()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);

    // 1. Check for expired awaiting ACKs (packets sent once with no retries)
    absolute_time_t now = get_absolute_time();
    for (auto it = m_awaiting_acks.begin(); it != m_awaiting_acks.end();)
    {
        if (absolute_time_diff_us(it->second.sent_time, now) >= (int64_t)m_ack_timeout_us)
        {
            Logger::print(LogLevel::DEBUG,
                          "AckCC1101: Packet ID %u to 0x%02X timed out without ACK. Cleared (no retries).\n",
                          it->first, it->second.rx_addr);
            m_last_error = Error::ACK_TIMEOUT;
            it = m_awaiting_acks.erase(it);
        }
        else
        {
            ++it;
        }
    }

    if (!can_transmit())
        return true;

    // 2. Drain high-priority ACK queue first
    fstxon_workmode();
    bool rssi_low_flag = m_rx_power_dbm < CC1101_RSSI_TARGET_BOTTOM;
    bool rssi_high_flag = m_rx_power_dbm > CC1101_RSSI_TARGET_TOP;

    for (const auto &ack : m_pending_acks)
    {
        AckPacket ack_packet;
        ack_packet.header.rx_addr = ack.addr;
        ack_packet.header.tx_addr = m_address;
        ack_packet.header.id = ack.id;
        ack_packet.header.flags.ack = true;
        ack_packet.header.flags.rssi_low = rssi_low_flag;
        ack_packet.header.flags.rssi_high = rssi_high_flag;
        ack_packet.header.length = sizeof(AckPacketHeader) - 1;

        Logger::print(LogLevel::TRACE, "AckCC1101: tx ACK for ID %u to 0x%02X\n", ack.id, ack.addr);
        send_packet((Packet &)ack_packet);
        wait_finish_tx();
        m_last_transmit_us = get_absolute_time();
    }
    m_pending_acks.clear();

    // 3. Transmit queued DATA packets exactly ONCE (no retries)
    while (!m_tx_queue.empty())
    {
        AckPacket packet = m_tx_queue.front();
        m_tx_queue.pop();

        packet.header.flags.rssi_low = rssi_low_flag;
        packet.header.flags.rssi_high = rssi_high_flag;

        Logger::print(LogLevel::TRACE, "AckCC1101: tx packet ID %u to 0x%02X (single-shot, no retries)\n",
                      packet.header.id, packet.header.rx_addr);

        send_packet((Packet &)packet);
        m_last_transmit_us = get_absolute_time();

        // Register packet into awaiting ACKs map with timestamp
        m_awaiting_acks[packet.header.id] = {packet.header.rx_addr, get_absolute_time()};
        wait_finish_tx();
    }

    receive_workmode();
    return true;
}

bool AckCC1101::update()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    return update_rx() && update_tx();
}

bool AckCC1101::have_data()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    return !m_received_msgs.empty();
}

bool AckCC1101::is_idle()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    return m_tx_queue.empty() && m_pending_acks.empty() && m_awaiting_acks.empty();
}

bool AckCC1101::is_tx_idle()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    return m_tx_queue.empty() && m_pending_acks.empty();
}

bool AckCC1101::is_ack_pending()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    return !m_awaiting_acks.empty();
}

bool AckCC1101::was_last_packet_acked() const
{
    return m_last_sent_acked;
}

uint16_t AckCC1101::get_last_acked_id() const
{
    return m_last_acked_id;
}

void AckCC1101::clear_rx()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    while (!m_received_msgs.empty())
        m_received_msgs.pop();
}

void AckCC1101::clear_tx()
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    while (!m_tx_queue.empty())
        m_tx_queue.pop();
    m_pending_acks.clear();
    m_awaiting_acks.clear();
}

void AckCC1101::set_target_address(uint8_t target_addr)
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    m_target_addr = target_addr;
}

uint8_t AckCC1101::get_target_address() const
{
    return m_target_addr;
}

void AckCC1101::set_ack_timeout_ms(uint32_t timeout_ms)
{
    ScopedMutexRecursive lock(&ack_cc1101_mutex);
    m_ack_timeout_us = timeout_ms * 1000;
}

uint32_t AckCC1101::get_ack_timeout_ms() const
{
    return m_ack_timeout_us / 1000;
}

AckCC1101::Error AckCC1101::get_last_error()
{
    Error err = m_last_error;
    m_last_error = Error::NONE;
    return err;
}

bool AckCC1101::is_connected()
{
    return m_target_addr != 0;
}
