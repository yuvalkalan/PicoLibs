#include "TCPCC1101.h"

auto_init_recursive_mutex(TCP_cc1101_mutex);

;
TCPCC1101::TCPCC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint gdo2, uint gdo0, uint8_t freq, uint8_t mode, uint8_t channel, uint8_t address) : CC1101(spi, miso, csn, sck, mosi, gdo2, gdo0, freq, mode, channel, address)
{
}

void TCPCC1101::init()
{

    CC1101::init();
    // set_output_power_level(m_tx_power_dbm);
    calibrate_tx_speed();
}

bool TCPCC1101::is_connected()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    return m_rx_addr != 0;
}

bool TCPCC1101::is_idle()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    return m_sending_packets.empty() && m_received_packets.empty() && m_pending_acks.empty();
}

bool TCPCC1101::have_data()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    return !m_received_packets.empty();
}

void TCPCC1101::clear_rx()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    m_msg_length = 0;
    m_received_packets.clear();
}

bool TCPCC1101::can_transmit()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    // check if have something to transmit
    if (m_sending_packets.empty() && m_pending_acks.empty())
        return false;

    bool rto_expired = get_absolute_time() - m_last_transmit_us >= TCP_RTO_FACTOR * m_tx_timeout_us;
    bool tx_timeout = get_absolute_time() - m_last_receive_us >= m_tx_timeout_us * TCP_TRANSMIT_TIMEOUT_FACTOR;
    return rto_expired && tx_timeout;
}

void TCPCC1101::calibrate_tx_speed()
{
    constexpr int TEST_COUNTER = 10;
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    // fill the tx buffer with blob and mesure time
    Packet packet;
    packet.header.length = CC1101_MAX_PACKET_LENGTH;
    auto start_time_us = get_absolute_time();
    fstxon_workmode();
    for (int i = 0; i < TEST_COUNTER; i++)
    {
        send_packet(packet);
    }
    wait_finish_tx();
    receive_workmode();
    auto end_time_us = get_absolute_time();
    m_tx_timeout_us = (uint32_t)((end_time_us - start_time_us) / TEST_COUNTER);
    Logger::print(LogLevel::DEBUG, "TCPCC1101 tx timeout: %d us\n", m_tx_timeout_us);
}

uint16_t TCPCC1101::check_bytes_received()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    if (m_received_packets.empty())
    {
        return 0;
    }

    uint16_t bytes_received = 0;
    uint16_t lowest_syn = m_ack + 1; // the next expected syn number
    for (const auto &entry : m_received_packets)
    {
        if ((int16_t)(entry.first - lowest_syn) < 0)
        {
            lowest_syn = entry.first;
        }
    }

    // while have the next packet, sum the bytes
    while (m_received_packets.find(lowest_syn) != m_received_packets.end())
    {
        bytes_received += m_received_packets[lowest_syn].header.length - sizeof(TCPPacketHeader);
        lowest_syn++;
    }

    return bytes_received;
}

void TCPCC1101::send(Msg &msg)
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);

    // split msg to packets
    // first send msg length
    uint16_t total_length = msg.length + sizeof(msg.length);
    uint16_t bytes_sent = 0;
    // printf("Sending message of length %d bytes\n", total_length);
    while (bytes_sent < total_length)
    {
        TCPPacketHandler handler;
        handler.packet.header.ack = m_ack;
        handler.packet.header.syn = m_syn++;
        handler.packet.header.flags.start = !bytes_sent; // start flag for the first packet
        handler.packet.header.rx_addr = m_rx_addr;       // set receiver address
        uint16_t bytes_to_send = std::min((uint16_t)(CC1101_MAX_PACKET_LENGTH - sizeof(TCPPacketHeader)), (uint16_t)(total_length - bytes_sent));
        handler.packet.header.length = sizeof(TCPPacketHeader) + bytes_to_send;
        memcpy(handler.packet.payload, (uint8_t *)&msg + bytes_sent, bytes_to_send);

        // send_packet(m_rx_addr, (uint8_t *)&handler.packet, sizeof(PacketHeader) + bytes_to_send);
        m_sending_packets[handler.packet.header.syn] = handler;
        bytes_sent += bytes_to_send;
    }
    // // print packets in sending queue
    // printf("Packets in sending queue:\n");
    // for (const auto &entry : sending_packets)
    // {
    //     const TCPPacketHandler &handler = entry.second;
    //     printf("Packet SYN: %d, ACK: %d, Flags: %02X, Length: %d (%d) -> ", handler.packet.header.syn, handler.packet.header.ack, handler.packet.header.flags, handler.packet.header.length, handler.packet.header.length - sizeof(TCPPacketHeader), (char *)handler.packet.payload);
    //     // print payload as bytes and chars
    //     for (int i = 0; i < handler.packet.header.length - sizeof(TCPPacketHeader); i++)
    //     {
    //         printf("%02X ", handler.packet.payload[i]);
    //     }
    //     printf("(");
    //     for (int i = 0; i < handler.packet.header.length - sizeof(TCPPacketHeader); i++)
    //     {
    //         printf("%c ", handler.packet.payload[i]);
    //     }
    //     printf(")\n");
    //     printf("\n");
    // }
}

bool TCPCC1101::receive(Msg &msg, uint32_t timeout_ms)
{
    // wait for packets and reassemble msg
    uint32_t start_time = to_ms_since_boot(get_absolute_time());
    uint16_t bytes_received = 0;
    while ((!m_msg_length || bytes_received < m_msg_length) && to_ms_since_boot(get_absolute_time()) - start_time < timeout_ms)
    {
        bytes_received = check_bytes_received();
        sleep_ms(1); // Give core1 time to update and prevent tight loop freezing
        // printf("Received %d/%d bytes\n", bytes_received, m_msg_length);
    }
    if (!m_msg_length || bytes_received < m_msg_length)
    {
        ScopedMutexRecursive lock(&TCP_cc1101_mutex);
        clear_rx();
        return false;
    }
    // reassemble msg

    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    std::vector<TCPPacket> sorted_packets; // create a vector of received packets for sorting
    for (auto &entry : m_received_packets)
    {
        sorted_packets.push_back(entry.second);
    }

    std::sort(sorted_packets.begin(), sorted_packets.end(), [](const TCPPacket &a, const TCPPacket &b)
              { return (int16_t)(a.header.syn - b.header.syn) < 0; }); // sort packets by syn number, taking into account wrap-around

    // copy sorted packets to msg buffer
    uint16_t bytes_copyed = 0;
    std::vector<TCPPacket> used_packets;
    for (const auto &packet : sorted_packets)
    {
        uint16_t payload_len = packet.header.length - sizeof(TCPPacketHeader);
        uint16_t bytes_to_copy = std::min(payload_len, (uint16_t)(m_msg_length - bytes_copyed));

        memcpy((uint8_t *)&msg + bytes_copyed, packet.payload, bytes_to_copy);
        bytes_copyed += bytes_to_copy;
        m_ack = packet.header.syn;
        used_packets.push_back(packet);
        if (bytes_copyed >= m_msg_length)
            break;
    }
    // remove used packets from received_packets
    for (const auto &packet : used_packets)
    {
        m_received_packets.erase(packet.header.syn);
    }
    return true;
}

void TCPCC1101::update_tx_power(TCPPacket &packet)
{
    return;
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    auto current_tx_power = m_tx_power_dbm;
    if (packet.header.flags.rssi_low)
    {
        if (m_tx_power_dbm < CC1101_TX_MAX_POWER)
            m_tx_power_dbm++;
    }
    if (packet.header.flags.rssi_high)
    {
        if (m_tx_power_dbm > CC1101_TX_MIN_POWER)
            m_tx_power_dbm--;
    }
    if (current_tx_power != m_tx_power_dbm)
    {
        Logger::print(LogLevel::DEBUG, "tx pwr -> %d\n", m_tx_power_dbm);
        set_output_power_level(m_tx_power_dbm);
    }
}

bool TCPCC1101::update_rx()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    // check for received packets, wait for a short time if no packets are received, and resend pending packets if their RTO has expired
    while (packet_available())
    {
        uint8_t sender, lqi;
        int8_t rssi_dbm;
        TCPPacket packet;
        if (get_payload((Packet &)packet, rssi_dbm, lqi))
        {
            m_last_receive_us = get_absolute_time();
            if (packet.header.flags.syn) // do not answer to new connection at this point!
            {
                Logger::print(LogLevel::WEAK_WARNING, "SYN flag!\n");
                continue;
            }
            m_rx_power_dbm = rssi_dbm;
            update_tx_power(packet);

            // check packet syn (filter out old msgs)
            if ((int16_t)(packet.header.syn - m_ack) <= 0)
            {
                Logger::print(LogLevel::WEAK_WARNING, "Old syn (%d)!\n", packet.header.syn);
                m_pending_acks.push_back({packet.header.tx_addr, packet.header.syn}); // send ack later
                continue;
            }

            if (packet.header.flags.start) // if this is the first packet of a message, extract the total message length
            {
                m_msg_length = (packet.payload[0] | (packet.payload[1] << 8)) + sizeof(uint16_t); // assuming little-endian encoding of length, add 2 bytes for the length field itself
            }
            // check if it's an ack for a sent packet
            if (packet.header.flags.ack)
            {
                // check if this packet exists in sending_packets
                if (m_sending_packets.find(packet.header.ack) != m_sending_packets.end())
                {
                    Logger::print(LogLevel::TRACE, "rx ack (%d)\n", packet.header.ack);
                    m_sending_packets.erase(packet.header.ack);
                }
                else
                {
                    Logger::print(LogLevel::WEAK_WARNING, "ACK not exist!\n");
                }
            }
            else
            {
                m_pending_acks.push_back({packet.header.tx_addr, packet.header.syn}); // send ack later

                // add packet to received_packets
                // check for duplicates
                if (m_received_packets.find(packet.header.syn) != m_received_packets.end())
                {
                    Logger::print(LogLevel::WEAK_WARNING, "Duplicate (%d)\n", packet.header.syn);
                    continue;
                }
                Logger::print(LogLevel::TRACE, "rx (%d)\n", packet.header.syn);
                m_received_packets[packet.header.syn] = packet;
            }
        }
    }
    return true;
}

bool TCPCC1101::update_tx()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    // send pending packets
    if (!can_transmit())
        return true;
    // Drain the ACK queue first (highest priority)
    fstxon_workmode();
    bool rssi_low_flag = m_rx_power_dbm < CC1101_RSSI_TARGET_BOTTOM;
    bool rssi_high_flag = m_rx_power_dbm > CC1101_RSSI_TARGET_TOP;
    for (const auto &ack : m_pending_acks)
    {
        TCPPacket ack_packet;
        ack_packet.header.rx_addr = ack.addr;
        ack_packet.header.ack = ack.syn;
        ack_packet.header.syn = m_syn;
        ack_packet.header.flags.ack = true;
        ack_packet.header.length = sizeof(TCPPacketHeader);
        ack_packet.header.flags.rssi_low = rssi_low_flag;
        rssi_low_flag = false;
        ack_packet.header.flags.rssi_high = rssi_high_flag;
        rssi_high_flag = false;
        Logger::print(LogLevel::TRACE, "tx ack (%d)\n", ack.syn);

#ifndef NDEBUG
        if (get_rand_32() % 5 != 0)
            send_packet((Packet &)ack_packet);
        else
            printf("dropped packet\n");
#else
        send_packet((Packet &)ack_packet);
#endif
        wait_finish_tx(); // acks are too fast for regular sending, wait until can send another one. TODO: remove
        m_last_transmit_us = get_absolute_time();
    }
    m_pending_acks.clear();

    for (auto it = m_sending_packets.begin(); it != m_sending_packets.end();)
    {
        if (it->second.retries >= TCP_MAX_RETRIES)
        {
            Logger::print(LogLevel::ERROR, "Packet with syn %d failed to send after %d retries\n", it->second.packet.header.syn, TCP_MAX_RETRIES);
            it = m_sending_packets.erase(it);
            wait_finish_tx();
            receive_workmode();
            disconnect();
            return false;
        }
        else
        {
            Logger::print(LogLevel::TRACE, "tx %d (%d)\n", it->second.packet.header.syn, it->second.retries + 1);
            it->second.packet.header.flags.rssi_low = rssi_low_flag;
            rssi_low_flag = false;
            it->second.packet.header.flags.rssi_high = rssi_high_flag;
            rssi_high_flag = false;
#ifndef NDEBUG
            if (get_rand_32() % 5 != 0)
                send_packet((Packet &)(it->second.packet));
            else
                printf("dropped packet\n");
#else
            send_packet((Packet &)(it->second.packet));
#endif
            m_last_transmit_us = get_absolute_time();
            it->second.retries++;
            ++it;
        }
    }
    wait_finish_tx();
    receive_workmode();
    return true;
}

bool TCPCC1101::update()
{
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    return update_rx() && update_tx();
}

bool TCPCC1101::connect(uint8_t rx_addr, uint32_t timeout_ms)
{
    {
        ScopedMutexRecursive lock(&TCP_cc1101_mutex);
        // clear data
        m_syn = get_rand_32();
        m_rx_addr = 0;
        clear_rx();
        m_sending_packets.clear();

        // send SYN packet ----------------------------------------------------------------------------
        TCPPacket syn_packet;
        syn_packet.header.length = sizeof(TCPPacketHeader);
        syn_packet.header.rx_addr = rx_addr;
        syn_packet.header.syn = m_syn;
        syn_packet.header.ack = 0;
        syn_packet.header.flags.syn = true;

        fstxon_workmode();
        send_packet((Packet &)syn_packet);
        wait_finish_tx();
        receive_workmode();
    }

    // wait for SYN-ACK packet --------------------------------------------------------------------
    uint32_t start_time = to_ms_since_boot(get_absolute_time());
    bool syn_ack_received = false;
    while (to_ms_since_boot(get_absolute_time()) - start_time < timeout_ms)
    {
        {
            ScopedMutexRecursive lock(&TCP_cc1101_mutex);
            if (packet_available())
            {
                TCPPacket recv_packet;
                int8_t rssi_dbm;
                uint8_t lqi;

                if (get_payload((Packet &)recv_packet, rssi_dbm, lqi))
                {
                    if (recv_packet.header.length >= sizeof(TCPPacketHeader))
                    {
                        if (recv_packet.header.flags.syn && recv_packet.header.flags.ack && recv_packet.header.tx_addr == rx_addr)
                        {
                            if (recv_packet.header.ack == m_syn)
                            {
                                m_ack = recv_packet.header.syn;
                                syn_ack_received = true;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    if (!syn_ack_received)
    {
        Logger::print(LogLevel::WEAK_WARNING, "Connection failed: SYN-ACK timeout\n");
        return false;
    }

    {
        ScopedMutexRecursive lock(&TCP_cc1101_mutex);
        // send ACK packet ----------------------------------------------------------------------------
        TCPPacket ack_packet;
        ack_packet.header.length = sizeof(TCPPacketHeader);
        ack_packet.header.rx_addr = rx_addr;
        ack_packet.header.syn = ++m_syn;
        ack_packet.header.ack = m_ack;
        ack_packet.header.flags.ack = true;

        fstxon_workmode();
        send_packet((Packet &)ack_packet);
        wait_finish_tx();
        receive_workmode();

        m_rx_addr = rx_addr;
        Logger::print(LogLevel::TRACE, "Connected successfully to address: 0x%02X, syn=%d, ack=%d\n", m_rx_addr, m_syn, m_ack);
    }
    return true;
}

bool TCPCC1101::accept(uint32_t timeout_ms)
{
    // wait for syn packet ------------------------------------------------------------------------
    bool syn_received = false;
    uint32_t start_time = to_ms_since_boot(get_absolute_time());
    uint8_t temp_rx_addr = 0;
    while (to_ms_since_boot(get_absolute_time()) - start_time < timeout_ms)
    {
        {
            ScopedMutexRecursive lock(&TCP_cc1101_mutex);
            if (packet_available())
            {
                TCPPacket recv_packet;
                int8_t rssi_dbm;
                uint8_t lqi;

                if (get_payload((Packet &)recv_packet, rssi_dbm, lqi))
                {
                    if (recv_packet.header.length >= sizeof(TCPPacketHeader))
                    {
                        if ((recv_packet.header.flags.syn) && !(recv_packet.header.flags.ack))
                        {
                            temp_rx_addr = recv_packet.header.tx_addr;
                            m_ack = recv_packet.header.syn;
                            syn_received = true;
                            break;
                        }
                    }
                }
            }
        }
    }
    if (!syn_received)
    {
        Logger::print(LogLevel::WEAK_WARNING, "Connection failed: SYN timeout\n");
        ScopedMutexRecursive lock(&TCP_cc1101_mutex);
        m_rx_addr = 0;
        return false;
    }

    // send SYN-ACK packet ------------------------------------------------------------------------

    {
        ScopedMutexRecursive lock(&TCP_cc1101_mutex);
        m_syn = get_rand_32();
        TCPPacket syn_ack_packet;
        syn_ack_packet.header.length = sizeof(TCPPacketHeader);
        syn_ack_packet.header.rx_addr = temp_rx_addr; // שולחים חזרה ללקוח
        syn_ack_packet.header.syn = m_syn;
        syn_ack_packet.header.ack = m_ack;
        syn_ack_packet.header.flags.syn = true;
        syn_ack_packet.header.flags.ack = true;

        fstxon_workmode();
        send_packet((Packet &)syn_ack_packet);
        wait_finish_tx();
        receive_workmode();
    }

    // wait for ACK -------------------------------------------------------------------------------
    while (to_ms_since_boot(get_absolute_time()) - start_time < timeout_ms)
    {
        {
            ScopedMutexRecursive lock(&TCP_cc1101_mutex);
            if (packet_available())
            {
                TCPPacket ack_packet;
                int8_t rssi_dbm;
                uint8_t lqi;

                if (get_payload((Packet &)ack_packet, rssi_dbm, lqi))
                {
                    if (ack_packet.header.length >= sizeof(TCPPacketHeader))
                    {
                        if ((ack_packet.header.flags.ack) && !(ack_packet.header.flags.syn))
                        {
                            if (ack_packet.header.ack == m_syn && ack_packet.header.tx_addr == temp_rx_addr)
                            {
                                m_syn++;
                                m_rx_addr = temp_rx_addr;
                                Logger::print(LogLevel::DEBUG, "Connection established. Client: 0x%02X syn=%d, ack=%d\n", m_rx_addr, m_syn, m_ack);
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }
    Logger::print(LogLevel::WEAK_WARNING, "Connection failed: ACK timeout\n");
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);
    m_rx_addr = 0;
    return false;
}

void TCPCC1101::disconnect()
{
    Logger::print(LogLevel::DEBUG, "Disconnecting...\n");
    ScopedMutexRecursive lock(&TCP_cc1101_mutex);

    // reset connection variables
    m_rx_addr = 0;
    m_sending_packets.clear();
    m_received_packets.clear();
    m_pending_acks.clear();
}
